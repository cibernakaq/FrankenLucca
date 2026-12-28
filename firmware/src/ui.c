/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments */
/* FELUCCA user interface.
 * Flat: SURF cards and panels on the palette's background, no rules, one type family (Inter Tight, three sizes), tracks
 * named by their numbers 1..4 on a cushion (icons.c trk_icon). Four columns <-> KNOB 1..4. Rendering is lazy:
 * every element remembers what it last drew and is redrawn only on change. */
static int project_save(uint32_t slot);
static void panel_setup(void);
static void project_load(uint32_t slot);
static int project_new(void);
static int proj_changed(void);
static int project_used(uint32_t slot);
static uint32_t chain_prepare(void);
static int up_used(uint32_t k);              /* user presets: upreset.c */
static int up_load(uint32_t k);
static uint32_t up_count(void);
static uint32_t up_nth(uint32_t n);
static uint32_t up_rank(uint32_t slot);
static uint32_t up_engine(uint32_t k);
static void up_name(uint32_t k, char *b);
static void up_slot_label(char *b, uint32_t k);
static void up_ui(uint32_t op, uint32_t k);
static int up_has_pat(uint32_t k);               /* user presets that hold a pattern */
static uint32_t up_pat_count(void);
static uint32_t up_pat_nth(uint32_t n);
static uint32_t up_pat_rank(uint32_t slot);
static void up_pat_load(track_t *t, uint32_t k);
#if FELUCCA_UNLEASHED
static void up_pat_fill(const track_t *t, uint32_t k, step_t *dst, uint16_t *out_len, uint8_t *out_div, uint8_t *out_swing, uint8_t *out_gate);
#endif
static void up_auto_name(char *b, uint32_t e, uint32_t k);   /* naming (ui_name.c) */
static void up_ui_named(uint32_t op, uint32_t k, const char *name, uint32_t cat);
static uint32_t up_cat(uint32_t k);
static int project_save_as(uint32_t slot, const char *name);
static int project_name(uint32_t slot, char *b);
static int project_info(uint32_t slot, char *b, uint16_t *len48, uint32_t *den, uint8_t *n);
static int project_rename(uint32_t slot, const char *name);
static int project_erase(uint32_t slot);
static void project_cur_name(char *b);
#if FELUCCA_UNLEASHED
#define FS1_KIND_N 11u
static uint32_t ul_usr_phr_count(void);
static const char *ul_usr_phr_label(uint32_t idx);
static int ul_usr_phr_fill_preview(uint32_t idx, step_t *dst, uint16_t *out_len, uint8_t *out_div, uint8_t *out_swg, uint8_t *out_gate);
static int ul_usr_phr_load_to_track(track_t *t, uint32_t idx);
static int ul_usr_phr_save_track(const track_t *t, const char *name_opt);
static int fs1_ui_avail(void);
static int fs1_ui_bank_open(void);
static int fs1_ui_is_virtual(uint32_t i);
static uint32_t fs1_ui_kind(void);
static uint32_t fs1_ui_count(void);
static uint32_t fs1_ui_cur(void);
static const char *fs1_ui_name(uint32_t i);
static void fs1_ui_ensure_scan(void);
static void fs1_ui_set_kind(uint32_t k);
static void fs1_ui_move(int32_t d);
static uint32_t fs1_ui_sig(void);
static void ul_mlib_ui_knob(uint32_t pg_idx, uint32_t slot, int32_t steps);
static void ul_mlib_ui_draw(uint32_t pg_idx);
static int ul_mlib_ui_touch(uint32_t pg_idx, int32_t rx, int32_t ry);
static int ul_mlib_load_selected(int auto_play);
static void ul_mlib_transport_btn(uint32_t action);
static uint32_t ul_mlib_ui_sig(void);
static int ul_mlib_is_playing(void);
static int ul_mlib_is_paused(void);
static int fs1_save_named(uint32_t kind, const char *name);
static int fs1_ui_load_cur(void);
static int fs1_ui_delete_cur(void);
static void fs1_auto_name(uint32_t kind, char *out, uint32_t cap);
static uint32_t fs1_row_lib_idx(uint32_t idx, uint32_t cnt);
#endif
static uint32_t user_of(const track_t *t)    /* user preset slot its sound came from, UP_SLOTS = none */
{
    return t->user && up_used(t->user - 1u) ? t->user - 1u : UP_SLOTS;
}
static uint32_t up_gen;                      /* bumped on every user bank change (redraws) */
#include "favorites.c"
#include "category.c"                   /* sound categories (Discussion #90): PRESETS > LIST */
#if FELUCCA_UNLEASHED
#include "unleashed/ul_preset_v2.h"
static uint32_t fs1_lib_count(void);
static const ul_ulp1_rec_t *fs1_lib_rec(uint32_t idx);
static const ul_lib_meta_t *fs1_lib_meta(uint32_t idx);
static int fs1_lib_apply(track_t *t, uint32_t idx);
static uint32_t ul_ext_fav_hash_of(uint32_t idx);
#ifndef UL_WS_TELEM_DEFINED
#define UL_WS_TELEM_DEFINED 1
typedef struct {
    char lbl[7];
    uint8_t val7;
} ul_ws_telem_slot_t;

typedef struct {
    ul_ws_telem_slot_t slot[8];
    uint32_t hash;
    uint8_t dirty;
} ul_ws_telem_t;

static ul_ws_telem_t ul_ws_telem;
#endif
static uint8_t br_sort_az = 1u;
static uint8_t br_eng_only = 1u; /* v5.28: default SAVE > PRESETS to active engine only */
static uint8_t br_tax_cat;       /* v5.45: 0=ALL, 1..UL_TAX_CAT_N */
static uint8_t br_tax_sub;       /* v5.45: 0=ALL, 1..UL_TAX_SUB_N */
static uint8_t br_tax_tag;       /* v5.45: 0=ALL, 1..UL_TAX_TAG_N */
static uint8_t br_find[4];
static uint32_t br_sig;
static uint8_t ul_keep_browser_filter;
static void ul_browser_reset_filters(void)
{
    br_sig = 0u;
    favorites.filter = 0u;
    ul_list_cat = 0u;
    br_sort_az = 1u;
    br_tax_cat = 0u;
    br_tax_sub = 0u;
    br_tax_tag = 0u;
    /* NOTE: br_eng_only is intentionally preserved across engine switches! */
    memset(br_find, 0, sizeof br_find);
    ul_ws_telem.dirty = 1u;
}
#endif
/* MENU's two-valued settings (ui_menu.c MENU_FLAGS), a bit each in a byte no engine uses (as ui_layer.c layer_seen):
 * saved with the settings; 0 in older ones = every setting's default (append-only: a new setting takes a new bit,
 * its default is 0) */
#define ui_prefs (favorites.factory[15][30])
#define PREF_LATCH 1u                          /* MENU > FX LATCH ON (#40) */
#define PREF_ANIM_OFF 2u                       /* MENU > ANIM OFF (#46): values snap (no rolling digits, no glide) */
#define PREF_ACCEL 4u                          /* MENU > KNOB ACCEL ON (#52): fast turns of wide values x2..x8 */
#define PREF_USB_FIXED 8u                      /* MENU > USB LEVEL FIXED: USB audio at the full level, MASTER after */
#define PREF_BPM_LOCK 16u                      /* MENU > BPM LOCK ON (#58): SELECT sets the tempo only with GLO held */
#define PREF_LARGE 32u                         /* MENU > LARGE ON (#15, Discussion #80): big knob labels and values
                                                * (ui_draw.c large_kind); clear in every older setting = OFF */
#define PREF_SERIAL_OFF 64u                    /* MENU > USB SERIAL OFF (#67): no serial console, the device enumerates as
                                                * audio + MIDI only (usb.c usb_cdc_switch); clear in every older setting = ON */
#define PREF_RESTORE_OFF 128u                  /* MENU > RESTORE LAST OFF (1.2, Discussion #130): no autosave written, none
                                                * restored at power-on (project.c); clear in every older setting = ON */
#define fx_latch ui_prefs
/* MENU > AUDIO CLICK, CLICK LEVEL, COUNT-IN (1.1, Discussion #131; click.c, seq.c): two bits each in another byte no
 * engine uses, saved with the settings: bits 0-1 CLICK (OFF REC ON), 2-3 CLICK LEVEL (stored 0 MID, 1 LOW, 2 HIGH),
 * 4-5 COUNT-IN (OFF, 1 BAR, 2 BARS); 0 in older settings = OFF / MID / OFF, so nothing clicks or counts in that did
 * not; 3 (unknown) reads as 0 (settings_persist.c puts it back). Bit 6 (1.2): MENU > SCALE LEDS ON (Discussion #127,
 * ui_input.c scale_leds; 0 in older settings = OFF). Bit 7 (1.5.5, #208): MENU > MIDI > AUTO SELECT ON */
#define ui_rec_prefs (favorites.factory[15][28])
#define PREF_REC 0xFF00u                       /* (menu_items.c MENU_FLAGS: a bit of ui_rec_prefs, << 8) */
#define PREF_SCALE_LEDS (0x40u << 8)
#define PREF_MIDI_FOLLOW (0x80u << 8)          /* 1.5.5 (#208): MENU > MIDI > AUTO SELECT ON, bit 7 of ui_rec_prefs (0 in
                                                * every older setting = OFF; ui_input.c midi_follow) */
/* 1.2: three more two-valued MENU settings, bits of another byte no engine uses, saved with the settings; 0 in older
 * settings = today's behaviour (append-only, as ui_prefs): bit 0 DISPLAY > SCOPE MIX (Discussion #165, fx.c scope_mix),
 * bit 1 CONTROL > STEP PREVIEW ON (Discussion #169, ui_input.c step_preview), bit 2 CONTROL > CHORD ENTRY ADD (#155,
 * ui_input.c seq_entry). 1.5: bit 3 SYSTEM > HELP ON (Discussion #156, ui_help.c). 1.5.5: bit 4 CONTROL > SELECT PAGE
 * (Discussion #188, ui_input.c: SELECT steps the pages; 0 = BPM, as before); bit 5 MIDI > SCREEN WAKE PANEL (scr_input:
 * only the panel wakes SCREEN OFF, as up to 1.5.1; 0, every older setting, = +MIDI, the default: a note-on too).
 * 1.5.6: bit 6 SELECT's second bit (#84: sel_mode). Bit 7 free */
#define ui_prefs2 (favorites.factory[15][24])
#define PREF_X 0xFF0000u                       /* (menu_items.c MENU_FLAGS: a bit of ui_prefs2, << 16) */
#define PREF_SCOPE_MIX (0x01u << 16)
#define PREF_PREVIEW (0x02u << 16)
#define PREF_CHORD_ADD (0x04u << 16)
#define PREF_HELP (0x08u << 16)
#define PREF_SEL_PAGE (0x10u << 16)
#define PREF_WAKE_PANEL (0x20u << 16)
#define PREF_SEL_HI (0x40u << 16)
#define PREF_CPU2_ON (0x80u << 16)              /* MENU > SYSTEM > 2ND CORE ON (BETA): the second core from the next
                                                 * power-on (main.c); clear = OFF, one core as 1.6 (every older setting:
                                                 * 1.6 never set bit 7). It turns itself OFF when core 1 misreads
                                                 * (bsp/chip/fm1_cpu1.h). (The 1.6.1 dual-core beta build had it the other
                                                 * way round, 0 AUTO / 1 OFF) */
/* MENU > CONTROL > SELECT: 0 BPM, 1 PAGE (1.5.5, #188), 2 MODW, 3 VEL (1.5.6, #84: ui_input.c sel_play), bit 4 and bit 6 of
 * ui_prefs2 (0 in every older setting = BPM; 1.5.5's PAGE keeps its bit; firmware before 1.5.6 reads MODW as BPM and
 * VEL as PAGE (its bit 4), before 1.5.5 both as BPM) */
enum { SEL_BPM, SEL_PAGE, SEL_MODW, SEL_VEL, SEL_N };
#if FELUCCA_UNLEASHED
static uint32_t sel_mode(void) { return (((ui_prefs2 >> 4) & 1u) ^ 1u) | ((ui_prefs2 >> 5) & 2u); }
#else
static uint32_t sel_mode(void) { return ((ui_prefs2 >> 4) & 1u) | ((ui_prefs2 >> 5) & 2u); }
#endif
/* 1.3 (Discussions #112, #134): MENU > DISPLAY > HOME, what the HOME page shows under its four cards: 0 SCOPE (the
 * oscilloscope, as before), 1 TRACKS (the four tracks as rows: ui_graph.c draw_home_tracks), 2 LEVELS (1.5, #134: the
 * rows of TRACKS, and KNOB 1..4 the LEVEL of T1..T4 in place of the engine's four: home_param). A byte of its own no
 * engine uses, saved with the settings; 0 in older settings = SCOPE; an unknown value (a later firmware's view) reads as
 * SCOPE and is kept as saved (1.3 / 1.4 read LEVELS so) */
#define ui_home_view (favorites.factory[15][26])
/* 1.5.6 (#212): MENU > DISPLAY > LEDS INV LO / INV HI: INV with the idle LEDs at the steady mid level (ui_input.c
 * ui_leds) instead of lit. The mode stays INV (settings_leds, panel.c: so firmware before 1.5.6 reads plain INV) and
 * this byte no engine uses holds the level: 1 LO, 2 HI; 0 (every older setting) or another value = INV as before.
 * Saved with the settings; read only while LEDS is INV (menu_items.c leds_row) */
#define ui_leds_inv (favorites.factory[15][25])
#if FELUCCA_UNLEASHED
/* Unleashed persistent settings bytes (ENGI_DIGITAL is retired; [28..31] preserved across FM4 migration):
 * [31] bit 0: CURVE STOCK, bit 1: EFFECTS OFF, bit 2: MIDI KNOBS OFF; [30]: 3D visualizer mode */
#define ui_ul_prefs (favorites.factory[ENGI_DIGITAL][31])
#define ui_ul_g3d   (favorites.factory[ENGI_DIGITAL][30])   /* 0 OFF, 1 AUTO, 2..12 DISC..HELIX */
#define UL_PREF_STOCK      1u
#define UL_PREF_FX_OFF     2u
#define UL_PREF_MKNOBS_OFF 4u
#define UL_PREF_G3D_INIT   8u
#define UL_PREF_DETAIL     16u
#endif
static uint32_t leds_inv(void) { return settings_leds == LEDS_INV && ui_leds_inv - 1u < 2u ? ui_leds_inv : 0u; }
enum { HV_SCOPE, HV_TRACKS, HV_LEVELS, HV_COUNT };
/* v5.48 Flagship 8-Control HOME knob modes & interactive scope view */
#if FELUCCA_UNLEASHED
enum {
    UL_HOME_8ENG = 0u, /* Default: K1..K8 = P_E0..P_E7 */
    UL_HOME_4P4  = 1u, /* K1..K4 = eng knob[0..3], K5..K8 = ATK/REL/DIST/REV */
    UL_HOME_MIX  = 2u  /* K1..K4 = eng knob[0..3], K5..K8 = T1..T4 LEVEL */
};
static uint8_t ul_home_knob_mode = UL_HOME_8ENG;
static uint8_t ul_home_scope_mode = 0u; /* 0 = SCOPE, 1 = FFT, 2 = 3D */
#endif
static int home_tracks(void) { return ui_home_view == HV_TRACKS || ui_home_view == HV_LEVELS; }
static int home_levels(void) { return ui_home_view == HV_LEVELS; }
enum { RP_CLICK, RP_LEVEL, RP_COUNTIN };
static uint32_t rp_get(uint32_t f)                     /* a field as the MENU steps it: 0..2 */
{
    uint32_t v = (ui_rec_prefs >> (2u * f)) & 3u;
    v = v == 3u ? 0u : v;
    return f == RP_LEVEL ? (v == 0u ? 1u : v == 1u ? 0u : 2u) : v;   /* (LEVEL: LOW MID HIGH, MID stored as 0) */
}
static void rp_apply(void)                             /* the settings into click.c / seq.c (every frame: ui_input) */
{
    click_mode = (uint8_t)rp_get(RP_CLICK);
    click_lvl = (uint8_t)rp_get(RP_LEVEL);
    cin_bars = (uint8_t)rp_get(RP_COUNTIN);
}
static void rp_put(uint32_t f, uint32_t v)
{
    uint32_t st = f == RP_LEVEL ? (v == 1u ? 0u : v == 0u ? 1u : 2u) : v % 3u;
    ui_rec_prefs = (uint8_t)((ui_rec_prefs & ~(3u << (2u * f))) | st << (2u * f));
    rp_apply();
}
/* MENU > STYLE (ui_menu.c): ST_FLAT ST_LINE (gfx.c) in another byte no engine uses, saved with the settings;
 * 0 in older ones = FLAT; 2, the retired PIXEL (1.0.1), reads as LINE; anything else unknown as FLAT (settings_persist.c). gfx.c draws from its copy, ux.style
 * (ui_draw.c style_apply) */
#define ui_style (favorites.factory[15][29])
static void draw_gaps(uint32_t y, uint32_t h);        /* (ui_draw.c) */

static uint8_t sync_reload;                  /* engine / preset / project / user preset loaded: editor RELOAD push */

static uint32_t col_dest_base, col_dest_x, col_dest_y, col_dest_h;
#define ACC T_THEME                /* values, curves */
#define VAL(c) (((col_dest_base + (c)) == ui.hot_col && ui.hot_t) ? T_ACCENT : T_THEME)   /* the knob just turned: accent */
#define RATIO(d, v) ((d)->max > (d)->min ? ((int32_t)(v) - (d)->min) * 1000 / ((d)->max - (d)->min) : -1)
/* layout: header 0..24, four cards 28..72 (57 px at x 3 + 59 c),
 * the panel 76..198 (a SURF area; the graphs live in it), footer 202..240; BG between them */
#define Y_HEAD 0
#define H_HEAD 24
#define Y_LABEL 28                    /* the cards */
#define Y_SEP_END 72
#define CARD_W 57
#define CARD_H 44
#define CARD_X(c) (3 + 59 * (int32_t)(c))
#define Y_GRAPH 76                    /* the panel */
#define H_GRAPH 122
#define Y_FOOT 202
#define H_FOOT 38
/* MENU > LARGE (large_kind below): on the value pages the cards are tall (28..132) and the panel a strip
 * (136..198); elsewhere (lists, rolls, layers) the layout above, its card labels in M */
#define LG_CARD_H 104
#define LG_Y_GRAPH 136
#define LG_H_GRAPH 62
#if FELUCCA_UNLEASHED
#include "unleashed/lote13/ul_view.h"
#include "unleashed/lote16/ul_mutator.h"
#include "unleashed/lote16/ul_help.h"
#endif

static struct {
    uint8_t home;
    uint8_t page;                /* index into PAGES */
    uint8_t fam_last[FAM_COUNT]; /* last page used per family */
    uint8_t bank;                /* SEQ: 16-step bank (follows the cursor) */
    uint16_t cursor;             /* SEQ: step being edited (STEP page KNOB 1 moves it) */
    uint8_t entry_open;          /* SEQ: keys held since the first press of this entry */
    uint8_t lane;                /* SEQ > STEP on a DRUM track (the grid): the lane the keys and KNOB 3 / 4 edit */
    uint8_t plk_src;             /* parameter locks (ui_input.c lock_*): the sound page whose KNOB 1..4 a step held
                                  * locks, PAGES index + 1; 0 = HOME's four */
    uint8_t plk_lane, plk_trk;   /* .. the grid: the lane and the track of the hits plk_rm takes away */
    step_mask_t plk_rm, plk_acc; /* .. the grid's step keys pressed on a hit (bit = step): it goes when the key is let
                                  * go, unless the key was held for a lock (its accent: plk_acc) */
    uint8_t hot_col, hot_t;      /* column whose knob was just turned (drawn white) */
    uint8_t menu;                /* 0 off, 1 list, 2 about + credits, 3 info (1.2) (HOME held) */
    uint8_t menu_sel;            /* MENU: the row (menu_items.c MI_*; its tab MI_TAB), kept while the device runs */
    uint8_t menu_row[5];         /* MENU: the row last picked in each tab, from its first (ALGORITHM comes back to it) */
    uint16_t menu_scroll;        /* continuous ABOUT + CREDITS position, pixels */
    uint32_t menu_sig, home_t0;  /* HOME press time (btn_hold) */
    uint8_t force;               /* full redraw pending */
    uint8_t msg_t;               /* transient message frames */
    uint8_t help_t;              /* 1.5, MENU > HELP ON: frames the page's hint stays in the footer (ui_help.c) */
    uint8_t bpm_t;               /* frames the BPM stays highlighted after a SELECT turn */
    uint8_t act;                 /* action pages: the column whose action OCT+ does, + 1; 0 = none (act_col) */
    uint8_t tl_clean;            /* SAVE > TOOLS: KNOB 2 turned on past INIT, CLEAN INIT picked (1.5.5, #190) */
    uint32_t rec_t0;             /* REC press time: a tap arms (btn_hold, no hold: held, REC opens its layer) */
    uint32_t save_t0;           /* SAVE press time (btn_hold: held = UNDO) */
    uint8_t confirm;             /* the OCT- / OCT+ dialog: CF_*, 0 = none */
    uint8_t confirm_trk;         /* the track it clears, the slot it overwrites */
    uint8_t uslot;               /* SAVE > USER: the selected user preset slot */
    uint8_t ppick;               /* SAVE > PHRASES: the pattern picked (pat_count list index) */
    uint8_t cl_on, cl_n, cl_note[4];   /* SCL > CHORD LEARN: on, notes played (ascending when kept) */
    uint8_t song_row;            /* SONG: the section selected, count selects + ADD */
    uint8_t song_trk;            /* SONG: the lane (track) selected, 0..NTRK-1 */
    uint16_t ev_row;             /* SEQ > AUTOMATION (ui_events.c ev_*): the row selected (0 PLAY / CLEAR, 1 QUANTIZE, the
                                  * last + ADD; 1.2: up to EV_ROWS, past 255) */
    uint16_t ev_step;            /* .. + ADD: the step */
    uint8_t ev_id;               /* .. and the parameter (or EV_CHANCE, EV_RATCH, EV_NUDGE, EV_VEL) it adds on */
    uint16_t ev_keep;            /* .. the CHANCE / RATCH / NUDGE row being edited (its EVC code, 0 none): listed at its default */
    uint8_t ev_vel;              /* .. 1.5: the VEL rows shown (+ ADD VEL's SHOW / HIDE; off when the page is entered) */
    uint8_t uboot;               /* main.c: seconds left before UPDATE MODE (OCT- + OCT+ held), 0 = none */
    uint32_t ly_t0;              /* the layer button's press time | 1, LY_* bits (ui_layer.c layer_gesture) */
    uint8_t ly;                  /* the layer whose button is down (LAYER_*), 0 = none */
    uint8_t layer;               /* the layer whose map is shown (LAYER_*), 0 = none */
    uint8_t lock;                /* #83: the layer locked open by a double tap (LAYER_*), 0 = none (ui_layer.c) */
    uint16_t pg_down;            /* page buttons down (panel ids) that act when let go */
    uint32_t layer_sig;          /* drawn-state cache of the map */
    char msg[24];
    char msg2[24];               /* a second message, shown when the first is over */
    uint32_t enc_t[NE];
    /* drawn-state cache */
    char col[8][32];
    uint32_t graph_sig, head_sig, foot_sig, frame;
    /* rolling digits (ui_draw.c roll_*): the eight cards (STD 0..3, DETAIL 0..7) and the header BPM */
    struct {
        char from[7];            /* the value rolling out; "" = idle */
        uint8_t t0;              /* (ui.frame) of the value's last change */
        int8_t dir;              /* +1: it went up (the old digit leaves upward), -1: down */
        uint8_t sig;             /* a card: what its value is of (label, unit, track, engine, palette) */
    } roll[9];
    int16_t roll_bpm;            /* the BPM last drawn */
    struct {                     /* MIDI LEARN (midi_learn.c; here, not loose globals: the audio ISR's data keeps its
                                  * layout and its cost, tests/target_budget.py) */
        uint8_t on;              /* MIDI LEARN is on */
        uint8_t pick, trk, id;   /* a parameter picked (1): its track and P_* id */
        volatile uint8_t io[2];  /* midi_control.c ml_arm, ml_heard */
    } ml;
    volatile uint8_t mpc[NTRK];  /* MIDI Program Change per track, 0x80 | program, 0 none (midi_control.c mpc_io: here
                                  * for the same reason as ml.io; midi_pc_poll) */
#if FELUCCA_UNLEASHED
    uint8_t mph_trk, mph_apre, mph_auser, mph_aeng, mph_pos, mph_amt;
    uint16_t mph_b;
    uint32_t play_t0;
    uint8_t play_src;
    uint8_t edit_fam;
    uint8_t trk_bank;            /* 0: T1..T4, 1: T5..T8 on 4-knob banks */
#endif
} ui;

#if FELUCCA_UNLEASHED
enum { PLAY_SRC_AUTO = 0, PLAY_SRC_STEP, PLAY_SRC_GEN, PLAY_SRC_SONG, PLAY_SRC_CAP, PLAY_SRC_N };
enum { UL_EFAM_HYB, UL_EFAM_VA, UL_EFAM_FM, UL_EFAM_PHY, UL_EFAM_SMP, UL_EFAM_BIO, UL_EFAM_MOD, UL_EFAM_EXP, UL_EFAM_N };
#define UL_EFAM_WT  UL_EFAM_HYB
#define UL_EFAM_MI  UL_EFAM_PHY
#define UL_EFAM_DRM UL_EFAM_BIO
typedef struct { const char *short_name, *full_name; uint8_t start, count; } ul_efam_t;
static const ul_efam_t UL_ENG_FAM[UL_EFAM_N] = {
    {"HYB/WT", "FLAGSHIP HYBRID & WT", 0u, 11u},
    {"VA/CLS", "VIRTUAL ANALOG & CLS", 11u, 10u},
    {"FM/CHS", "FM, WAVE, PHS & CHS",  21u, (uint8_t)(5u + FELUCCA_FM4)},
    {"PHYS",   "PHYSICAL, BRASS & KY", (uint8_t)(26u + FELUCCA_FM4), 14u},
    {"SMP/VX", "GRANULAR, SMP & VOX",  (uint8_t)(40u + FELUCCA_FM4), 9u},
    {"BIO/PR", "BIO, NOISE & PERC",    (uint8_t)(49u + FELUCCA_FM4), 6u},
    {"MOD/AI", "MODULAR, AI & WASM",   (uint8_t)(55u + FELUCCA_FM4), 4u},
    {"EXP/SP", "SPECTRAL & MICROSD",   (uint8_t)(59u + FELUCCA_FM4), 14u},
};
typedef char ul_efam_fits[(73u + FELUCCA_FM4) == NENG_SHOWN ? 1 : -1];
static uint32_t ul_efam_of_eng(uint32_t eng)
{
    uint32_t rk = eng_rank(eng), f;
    for (f = 0; f < UL_EFAM_N; f++)
        if (rk >= UL_ENG_FAM[f].start && rk < (uint32_t)UL_ENG_FAM[f].start + UL_ENG_FAM[f].count)
            return f;
    return 0u;
}
static uint8_t ul_xyz_spring[NTRK];
static void chain_play_ui(void);
static const page_t *cur_page(void);
static void ui_message(const char *s);
static uint32_t play_src_active(void)
{
    uint32_t ti = song.sel % NTRK;
    if (chain.running || chain.armed)
        return PLAY_SRC_SONG;
    if (ui.play_src >= PLAY_SRC_STEP && ui.play_src < PLAY_SRC_N)
        return ui.play_src;
    if (!ui.home && cur_page()->graph == GR_SONG)
        return PLAY_SRC_SONG;
    if (cap.state[ti] == 1u)
        return PLAY_SRC_CAP;
    if (ts_cfg.trk[ti].mode != TS_ENG_OFF)
        return PLAY_SRC_GEN;
    return PLAY_SRC_STEP;
}
static const char *play_src_name(uint32_t s)
{
    static const char *const N[PLAY_SRC_N] = {"STEP SEQ", "STEP SEQ", "LIVE GEN", "SONG", "CAPTURE"};
    return N[s < PLAY_SRC_N ? s : 0u];
}
static uint32_t play_src_sig(void)
{
    uint32_t ti = song.sel % NTRK;
    return (uint32_t)play_src_active() * 17u + (uint32_t)ui.play_src * 53u + (uint32_t)chain.running * 7u +
           (uint32_t)chain.armed * 13u + (uint32_t)cap.state[ti] * 11u + (uint32_t)ts_cfg.trk[ti].mode * 29u;
}
static void play_src_cycle(void)
{
    uint32_t ti = song.sel % NTRK;
    uint32_t cur = play_src_active();
    uint32_t next = (cur % 4u) + 1u;
    ui.play_src = (uint8_t)next;
    if (next == PLAY_SRC_STEP) {
        if (chain.running || chain.armed) {
            chain.running = 0;
            chain.armed = 0;
        }
        ts_cfg.trk[ti].mode = TS_ENG_OFF;
        if (cap.state[ti] == 1u)
            cap_toggle(ti);
        ui_message("PLAY: STEP SEQ");
    } else if (next == PLAY_SRC_GEN) {
        if (chain.running || chain.armed) {
            chain.running = 0;
            chain.armed = 0;
        }
        ts_ensure_defaults();
        if (ts_cfg.trk[ti].mode == TS_ENG_OFF) {
            ts_cfg.trk[ti].mode = TS_ENG_TURING;
            ts_reset_track_seed(ti);
        }
        ui_message("PLAY: LIVE GEN");
    } else if (next == PLAY_SRC_SONG) {
        if (song.playing && !chain.running && chain_config.count)
            chain_play_ui();
        ui_message(chain_config.count ? "PLAY: SONG" : "PLAY: SONG (EMPTY)");
    } else {
        if (chain.running || chain.armed) {
            chain.running = 0;
            chain.armed = 0;
        }
        cap_ensure_defaults();
        if (cap.ln[ti] > 0u && cap.state[ti] != 1u)
            cap_toggle(ti);
        ui_message(cap.ln[ti] ? "PLAY: CAPTURE" : "PLAY: CAP (EMPTY)");
    }
    ui.force = 1;
}
#endif

enum { CF_NONE, CF_CLEAR_SEQ, CF_CLEAR_TRK, CF_OVR_PROJ, CF_OVR_USER, CF_LOAD_PAT,
       CF_DEL_ROW, CF_CLEAR_SONG, CF_INIT_SOUND, CF_CLEAR_MOTION, CF_ERASE_USER, CF_ERASE_PROJ, CF_CLEAN_SOUND,
       CF_CLEAR_ALL, CF_LOAD_PROJ, CF_LEARN_CLEAR, CF_ERASE_FILE, CF_CLEAR_ALL_SEQ };
                                  /* ui.confirm: TOOLS' clears; SAVE over a used slot; a pattern over the user's steps;
                                   * USER ERASE; PROJECT ERASE (1.5.5, #199); CLEAN INIT (1.5.5, #190);
                                   * MENU > SYSTEM > CLEAR ALL (1.8, #266); PROJECT LOAD over changes not saved (1.8) */

/* MENU > DISPLAY > SCREEN OFF (1.1.5): after a while with no input on the panel the screen goes dark (the backlight
 * stays on: lcd.c lcd_power)
 * (a picture held for hours can stay faintly on the panel); the sound, the sequencer, MIDI and USB go on, the LEDs
 * stay as they are. NEVER (the default since 1.1.5.1), 5, 15, 30, 60 minutes, kept in a byte no engine uses, saved
 * with the settings (SCR_CODE). 1.1.5 stored value ^ 3, 0 (its default and every older setting) being 30 MIN; 1.1.5.1
 * reads that 0 as NEVER (the new default: the panel went dark for good on 1.1.5, see lcd.c lcd_power) and keeps the
 * other codes, 30 MIN now 4. Unknown codes read as NEVER.
 * Input is the panel's: a button or key held or pressed, a knob turned (not the editor or MASTER, an analogue pot);
 * 1.5.5: with MENU > MIDI > SCREEN WAKE +MIDI (the default; PANEL: the panel only, as before) a MIDI IN note-on too,
 * USB or TRS, on any channel that plays a track (seq.c midi_seen: the ISR only sets its bit), not clock, CC or SysEx.
 * The press, key or turn that wakes it is swallowed: no note (seq.c kb_asleep), no button, no value, until everything
 * is let go and the knobs rest for SCR_EAT_MS; a MIDI note that wakes it is not: it plays, as every MIDI note does.
 * A dialog, the count-in and the UPDATE MODE countdown keep it on (and wake it); the crash screen, UPDATE and UBOOT wake it at once (lcd_wake_now).
 * Off: lcd_power(0) (DISPOFF, SLPIN) and nothing is drawn. Waking, a frame at a time (never a wait in
 * the loop): 120 ms after the SLPIN, SLPOUT (lcd_power(1)); 120 ms after that one frame redraws everything
 * (ui.force), then DISPON (lcd_power(2)) */
#define ui_scr (favorites.factory[15][27])
/* MENU > ANIM IDLE (1.2, Discussion #135; menu_items.c, ui_input.c idle_leds): bit 0, the LEDs' idle animation, in a
 * byte no engine uses, kept with the settings; 0 in every older setting = off. The other bits: 0 (room for a delay) */
#define ui_idle (favorites.factory[15][10])
#define SCR_DEF 0u                                     /* NEVER (1.1.5.1; 1.1.5: 30 MIN) */
static const uint8_t SCR_CODE[5] = {0, 2, 1, 4, 7};    /* the stored byte of NEVER 5 15 30 60 MIN (1.1.5: 3 2 1 0 7) */
static const uint8_t SCR_DEC[8] = {0, 2, 1, 0, 3, 0, 0, 4};   /* .. and back (3: 1.1.5's NEVER; 5, 6 unknown) */
#define SCR_EAT_MS 300u
static const uint8_t SCR_MIN[5] = {0, 5, 15, 30, 60};  /* NEVER, minutes */
enum { SCR_ON, SCR_OFF, SCR_WAKE, SCR_SLPOUT, SCR_SHOW };
static struct {
    uint8_t st;                  /* SCR_*: SCR_WAKE asked, SCR_SLPOUT sent, SCR_SHOW the frame that redraws */
    uint8_t eat;                 /* the wake gesture: panel input swallowed (ui_input) */
    uint32_t idle;               /* fm1_ms of the last panel input (or blocker) */
    uint32_t t;                  /* fm1_ms of the last panel command (SLPIN, SLPOUT) */
    uint32_t eat_t;              /* fm1_ms of the last swallowed knob detent */
} scrn;
static uint32_t scr_get(void)                          /* the MENU's value: 0 NEVER .. 4 60 MIN */
{
    return ui_scr < NELEM(SCR_DEC) ? SCR_DEC[ui_scr] : SCR_DEF;
}
static void scr_put(uint32_t v)                        /* (the time counts from the change: the editor's too) */
{
    ui_scr = SCR_CODE[v < NELEM(SCR_MIN) ? v : SCR_DEF];
    scrn.idle = fm1_ms;
}
static void scr_wake(void)
{
    if (scrn.st == SCR_OFF)
        scrn.st = SCR_WAKE;
    scrn.eat = 1;
}
static void scr_wake_now(void)                         /* main.c: the crash screen, UPDATE, UBOOT */
{
    if (scrn.st != SCR_ON)
        lcd_wake_now();
    scrn.st = SCR_ON;
    scrn.idle = fm1_ms;
}
static uint8_t mf_seen;          /* 1.5.5 (#208): the MIDI IN notes of this pass (seq.c midi_seen, taken at every pass's
                                  * start: ui_input.c midi_take), bit per track; AUTO SELECT's (midi_follow) */
/* ui_input, every pass: 1 = the pass is swallowed (the screen dark or waking, or the wake gesture going on) */
static int scr_input(uint32_t pressed, uint32_t notes)
{
    uint32_t held = fm1_in.buttons | fm1_in.notes, k;
    int32_t moved = 0;
    if (pressed | notes | held | panel_moved)
        scrn.idle = fm1_ms;
    panel_moved = 0;
    if (mf_seen && !(ui_prefs2 & (PREF_WAKE_PANEL >> 16))) {     /* +MIDI: a note-on since the last pass keeps it on,
                                                                 * wakes it; nothing swallowed (the note has played) */
        scrn.idle = fm1_ms;
        if (scrn.st == SCR_OFF)
            scrn.st = SCR_WAKE;
    }
    if (scrn.st == SCR_ON && !scrn.eat)
        return 0;
    for (k = 0; k < NE; k++)                           /* (every knob's turns go) */
        moved |= panel_enc(k);
    panel_moved = 0;
    if (moved)
        scrn.eat_t = scrn.idle = fm1_ms;
    if (pressed | notes | held | (uint32_t)moved)
        scr_wake();
    if (scrn.st != SCR_ON || held || (int32_t)(fm1_ms - scrn.eat_t) < (int32_t)SCR_EAT_MS)
        return 1;
    scrn.eat = 0;                                       /* all let go, the knobs at rest: input again */
    kb_asleep = 0;
    return 0;
}
/* ui_draw, every frame: 1 = draw it */
static int scr_frame(void)
{
    uint32_t lim = SCR_MIN[scr_get()] * 60000u;
    if (ui.confirm || ui.uboot || seq_counting()) {    /* (never dark under these) */
        scrn.idle = fm1_ms;
        if (scrn.st == SCR_OFF)
            scr_wake();
    }
    switch (scrn.st) {
    case SCR_ON:
        if (!lim || (int32_t)(fm1_ms - scrn.idle) < (int32_t)lim)   /* (signed: robust to a wrap) */
            return 1;
        lcd_power(0);
        scrn.st = SCR_OFF;
        scrn.t = fm1_ms;
        scrn.eat = 1;
        kb_asleep = 1;
        break;
    case SCR_WAKE:
        if (fm1_ms - scrn.t >= 120u) {
            lcd_power(1);
            scrn.st = SCR_SLPOUT;
            scrn.t = fm1_ms;
        }
        break;
    case SCR_SLPOUT:
        if (fm1_ms - scrn.t >= 120u) {
            scrn.st = SCR_SHOW;
            ui.force = 1;
            return 1;
        }
        break;
    case SCR_SHOW:
        return 1;
    }
    ui.msg_t = 0;                                      /* (dark: what would have shown is over; a clean page back) */
    ui.msg2[0] = 0;
    ui.hot_t = ui.bpm_t = 0;
    return 0;
}
static void scr_shown(void)                            /* after the frame: the redrawn page on */
{
    if (scrn.st != SCR_SHOW)
        return;
    lcd_power(2);
    scrn.st = SCR_ON;
    scrn.idle = fm1_ms;
}

static const page_t *page_over;   /* a quick layer's own four knobs (ui_layer.c), while it edits or draws them */
static const page_t *cur_page(void) { return page_over ? page_over : &PAGES[ui.page]; }

/* MENU > LARGE (#15, Discussion #80: what KNOB 1..4 do, in bigger type). Per page type:
 *   LK_TALL  HOME and the value pages (EDIT ENV LFO MOD FX SLICER SCL CHORD ARP VOICE, MIXER, CLOCK,
 *            TOOLS): tall cards (a K1..K4 keycap, the icon, the label in M, the value in L,
 *            in M or S when L is too wide or lacks a glyph for any value of the knob (#251: one size per knob,
 *            ui_draw.c span_face), the unit under it, the gauge), the panel a strip: HOME's
 *            scope, ENV's ADSR, LFO's wave, MIXER's four tracks (name, state, meter) small; the
 *            page's title and number in L on the others (their charts cannot be read that small);
 *   LK_LABEL the list and graph pages (PRESETS, USER, PROJECT, PHRASES, SONG, the piano roll and the drum grid,
 *            AUTOMATION, SLICES), HOME with MENU > HOME TRACKS (1.3) and the quick layers' maps: the layout as it
 *            is, the card labels in M;
 *   LK_OFF   LARGE off; the menu (its own LARGE: ui_menu.c), the dialogs and NAME keep their own layout in every case. */
enum { LK_OFF, LK_LABEL, LK_TALL };
static uint32_t large_kind(void)
{
    uint32_t g;
#if FELUCCA_UNLEASHED
    if (ul_view_wide() || ul_view_dense_active())
        return LK_OFF;
#endif
    if (!(ui_prefs & PREF_LARGE))
        return LK_OFF;
    if (ui.layer)
        return LK_LABEL;
    if (ui.home)                                        /* (HOME > TRACKS: its rows need the panel, the cards as on */
        return home_tracks() ? LK_LABEL : LK_TALL;      /* a list page; the rows' names in M: draw_home_tracks) */
    g = cur_page()->graph;
    return g == GR_BROWSE || g == GR_SLOTS || g == GR_USER || g == GR_PATS || g == GR_SONG || GR_ROLL == g ||
           g == GR_SLICES || g == GR_EVENTS
#if FELUCCA_UNLEASHED
           || g == GR_BFIND || g == GR_PARTS || g == GR_PARTS2 || g == GR_FILES
#endif
           ? LK_LABEL : LK_TALL;
}
/* the geometry of the page shown: the cards' height, the panel's top and height */
static uint32_t card_h(void)
{
#if FELUCCA_UNLEASHED
    return ul_lay.card_h ? ul_lay.card_h : (large_kind() == LK_TALL ? LG_CARD_H : CARD_H);
#else
    return large_kind() == LK_TALL ? LG_CARD_H : CARD_H;
#endif
}
static uint32_t graph_y(void)
{
#if FELUCCA_UNLEASHED
    return ul_lay.graph_y ? ul_lay.graph_y : (large_kind() == LK_TALL ? LG_Y_GRAPH : Y_GRAPH);
#else
    return large_kind() == LK_TALL ? LG_Y_GRAPH : Y_GRAPH;
#endif
}
static uint32_t graph_h(void)
{
#if FELUCCA_UNLEASHED
    return ul_lay.graph_h ? ul_lay.graph_h : (large_kind() == LK_TALL ? LG_H_GRAPH : H_GRAPH);
#else
    return large_kind() == LK_TALL ? LG_H_GRAPH : H_GRAPH;
#endif
}
static int large_face_has(const char *s)                /* every glyph of s in the sparse L face */
{
    for (; *s; s++)
        if (glyph_at(&AF_L, fold(&AF_L, (uint8_t)*s)) < 0)
            return 0;
    return 1;
}
static int32_t ink_w(const aafont_t *f, const char *s)
{
    int32_t b[4];
    text_ink(f, s, b);
    return b[2] > b[0] ? b[2] - b[0] : 0;
}

/* the quick layers (ui_layer.c): a button held, the keys and KNOB 1..4 are its shortcuts, its map over the page */
enum { LAYER_NONE, LAYER_FX, LAYER_GLO, LAYER_SCL, LAYER_EDIT, LAYER_SEQ, LAYER_REC, LAYER_N };
static void draw_layer(void);
static const char *layer_head(void);
static int layer_locked(void);
static uint32_t layer_leds(uint32_t *br);
static uint32_t layer_btn(void);

/* FM operator pages belong to DIGITAL; they never appear on other instruments (without FELUCCA_FM4: never). SLICES:
 * a SLICE track's (ui_slice.c); LANES / LANES 2 a DRUM track's (its lane levels); FILTER an ANALOG track's; OPERATOR, OP ENV, OPERATOR 2 an FM6
 * track's (its patch's operators, ui_fm6op.c) */
static int page_visible(uint32_t i)
{
    if (PAGES[i].eng)
        return TSEL->eng_req % NENGINES == PAGES[i].eng - 1u;
#if FELUCCA_UNLEASHED
    if (PAGES[i].id[0] == P_E4 && PAGES[i].scope == SC_ENGINE && TSEL->eng_req % NENGINES == ENGI_P600)
        return 0;
#endif
    if (PAGES[i].scope == SC_TRACK && PAGES[i].id[0] >= P_LN0 && PAGES[i].id[0] <= P_LN7)
#if FELUCCA_UNLEASHED
        return TSEL->eng_req % NENGINES == ENGI_DRUM || TSEL->eng_req % NENGINES == ENGI_DRUMX ||
               TSEL->eng_req % NENGINES == ENGI_HEX;
#else
        return TSEL->eng_req % NENGINES == ENGI_DRUM;
#endif
    if (PAGES[i].id[0] == P_FTYPE)                    /* FILTER (1.5, #104): ANALOG's */
        return (TSEL->eng_req % NENGINES) == 0u;
    if (PAGES[i].graph >= GR_FMOP && PAGES[i].graph <= GR_FMENV)
        return TSEL->eng_req % NENGINES == ENGI_FM6;
#if FELUCCA_UNLEASHED
    if (PAGES[i].graph == GR_SK_LANE)
        return TSEL->eng_req % NENGINES == ENGI_DRUM || TSEL->eng_req % NENGINES == ENGI_DRUMX ||
               TSEL->eng_req % NENGINES == ENGI_HEX;
    if (PAGES[i].graph >= GR_P5OSC && PAGES[i].graph <= GR_P5MOD)
        return TSEL->eng_req % NENGINES == ENGI_P5;
    if (PAGES[i].graph == GR_PLAITS_PRO)
        return TSEL->eng_req % NENGINES == ENGI_PRISM;
    if (PAGES[i].graph == GR_BRAIDS_PRO)
        return TSEL->eng_req % NENGINES == ENGI_MACRO;
    if (PAGES[i].graph == GR_VAPRO_PRO)
        return TSEL->eng_req % NENGINES == ENGI_VAPRO;
    if (PAGES[i].graph == GR_WAVE_PRO)
        return TSEL->eng_req % NENGINES == ENGI_WAVE;
    if (PAGES[i].graph == GR_H8_TMPL)
        return TSEL->eng_req % NENGINES == ENGI_HYPER8;
    if (PAGES[i].graph == GR_WAVESCAN)
        return TSEL->eng_req % NENGINES == ENGI_HYPER8 || TSEL->eng_req % NENGINES == ENGI_VITALIS;
    if (PAGES[i].graph == GR_ADD_PRO)
        return TSEL->eng_req % NENGINES == ENGI_ADDITIVE64;
    if (PAGES[i].graph == GR_WSEQ_USR)
        return TSEL->eng_req % NENGINES == ENGI_WSEQ;
    if (PAGES[i].graph == GR_SLICE_PRO)
#if FELUCCA_SLICE
        return ENGINES[TSEL->eng_req % NENGINES] == &ENG_SLICE;
#else
        return 0;
#endif
    if (PAGES[i].graph == GR_SEEDS_PRO)
        return TSEL->eng_req % NENGINES == ENGI_SEEDS;
    if (PAGES[i].graph == GR_VEC_ENV)
        return TSEL->eng_req % NENGINES == ENGI_VECTOR;
    if (PAGES[i].graph == GR_B3_BARS)
        return TSEL->eng_req % NENGINES == ENGI_WHEEL;
    if (PAGES[i].graph == GR_SUBH_DIV)
        return TSEL->eng_req % NENGINES == ENGI_SUBHARM;
    if (PAGES[i].graph == GR_SURGE_SCN)
        return TSEL->eng_req % NENGINES == ENGI_SURGE;
    if (PAGES[i].graph == GR_VOX_SATB)
        return TSEL->eng_req % NENGINES == ENGI_VOXPRO;
    if (PAGES[i].graph == GR_MODX_PB)
        return TSEL->eng_req % NENGINES == ENGI_MODULARX;
    if (PAGES[i].graph == GR_FAUNA_EXT)
        return TSEL->eng_req % NENGINES == ENGI_FAUNA;
    if (PAGES[i].graph == GR_VTL_WARPB)
        return TSEL->eng_req % NENGINES == ENGI_VITALIS;
    if (PAGES[i].graph == GR_MRD_TRAJ)
        return TSEL->eng_req % NENGINES == ENGI_MORPHO_RD;
    if (PAGES[i].graph == GR_J106_PRO)
        return TSEL->eng_req % NENGINES == ENGI_JUNO;
    if (PAGES[i].graph == GR_GTR_ARTIC)
        return ul_sartic_is_string_eng(TSEL->eng_req % NENGINES);
    if (PAGES[i].graph == GR_FAUNA_PRO)
        return TSEL->eng_req % NENGINES == ENGI_FAUNA;
#endif
#if FELUCCA_SLICE
    if (PAGES[i].graph == GR_SLICES)
        return ENGINES[TSEL->eng_req % NENGINES] == &ENG_SLICE;
#else
    if (PAGES[i].graph == GR_SLICES)
        return 0;
#endif
    return !(PAGES[i].fam == FAM_EDIT && PAGES[i].id[0] >= P_FM1_ATK &&
             PAGES[i].id[0] <= P_FM4_LEVEL) || (FELUCCA_FM4 && TSEL->eng_req % NENGINES == ENGI_DIGITAL);
}

static int page_visible_for_trk(uint32_t pi, uint32_t ti)
{
    uint8_t saved = song.sel;
    int vis;
    song.sel = (uint8_t)(ti % NTRK);
    vis = page_visible(pi);
    song.sel = saved;
    return vis;
}

static uint32_t page_first(uint32_t fam)
{
    uint32_t i;
    for (i = 0; i < NPAGES; i++)
        if (PAGES[i].fam == fam && page_visible(i))
            return i;
    for (i = 0; i < NPAGES; i++)
        if (PAGES[i].fam == fam)
            return i;
    return 0;
}

/* transient message in the top bar, right of the transport and the BPM: a + b */
static void ui_say(const char *a, const char *b)
{
    uint32_t n;
    str_cpy(ui.msg, a, sizeof ui.msg);
    n = str_len(ui.msg);
    str_cpy(ui.msg + n, b, sizeof ui.msg - n);
    n = str_len(ui.msg);
    ui.msg_t = (uint8_t)(n > 25u ? 90u : 40u + 2u * n);   /* (1.8: longer words stay longer, ~0.7..1.5 s) */
    ui.msg2[0] = 0;
}

static void ui_message(const char *s) { ui_say(s, ""); }
/* a message led by an icon: its first byte (ui_draw.c draw_head draws the icon, then the words) */
#define MSG_NOFILE "\x01"                      /* the no-file icon (ICON_X_NOFILE) */
/* a missing sample (ui_input.c sample_notice): NO SAMPLE (SAMPLE NOT FOUND, the SLICES page's, is 4 px too wide
 * for the header's 130 px after the icon) */
#define MSG_NO_SAMPLE MSG_NOFILE "NO SAMPLE"

static int chain_busy(void) { return chain.running || chain.armed; }
/* Main loop only, with interrupts enabled. PLAY may be consumed between reads;
 * take one coherent snapshot before a flash operation or song preparation. */
static int transport_busy(void)
{
    int busy;
    fm1_irq_off();
    busy = song.playing || chain_busy() || transport_req == 1u || seq_counting();   /* (a count-in: as playing) */
    fm1_irq_on();
    return busy;
}
static void chain_play_ui(void)
{
    uint32_t rc = chain_prepare();
    if (!rc) {
        ui.force = 1;
    } else if (rc >= 3u) {
        char b[8] = "A EMPTY";
        b[0] = (char)('A' + rc - 3u);
        ui_say("PATTERN ", b);
    } else {
        ui_message(rc == 1u ? "ADD A SECTION" : "STOP FIRST");
    }
}


/* parameter locks: a page whose KNOB 1..4 can lock (a track's sound: one of its parameters can be motion; not MOD's
 * slots), the parameter KNOB k locks (ui.plk_src's page, HOME's four), 0xFF = none */
static int lock_page_ok(uint32_t i)
{
    uint32_t k;
    if (i >= NPAGES || (PAGES[i].scope != SC_TRACK && PAGES[i].scope != SC_ENGINE) || PAGES[i].graph == GR_MOD)
        return 0;
    for (k = 0; k < 4u; k++)
        if (PAGES[i].id[k] != 0xFFu && motion_param(PAGES[i].id[k]))
            return 1;
    return 0;
}
static uint32_t lock_id(uint32_t k)
{
    uint32_t id = ui.plk_src && lock_page_ok(ui.plk_src - 1u) ? PAGES[ui.plk_src - 1u].id[k & 3u]
                                                               : ENGINES[TSEL->eng_req % NENGINES]->knob[k & 3u];
    return id < P_COUNT && motion_param(id) ? id : 0xFFu;
}

static void ev_enter(void);
/* 1.5 (Discussion #156): MENU > HELP ON: a page entered (here, go_home) shows its hint in the footer for ~2 s
 * (ui_help.c, ui_draw.c draw_foot) */
#define HELP_FRAMES 120u                       /* (~2 s at the UI's ~60 frames a second) */
static int help_on(void) { return (ui_prefs2 & (PREF_HELP >> 16)) != 0u; }
/* 1.5.5 (#208): a MIDI IN note into track k lights its number cushion for MLIT_MS (the header's for the selected track,
 * HOME TRACKS / LEVELS, the MIXER); midi_lit_ms[k]: fm1_ms | 1 of the last (ui_input.c midi_take), 0 none */
#define MLIT_MS 90u
static uint32_t midi_lit_ms[NTRK];
static int midi_lit(uint32_t k) { return midi_lit_ms[k % NTRK] && (fm1_ms | 1u) - midi_lit_ms[k % NTRK] < MLIT_MS; }
static void help_start(void) { ui.help_t = (uint8_t)(help_on() ? HELP_FRAMES : 0u); }
static void page_entered(void)
{
    const page_t *pg = cur_page();
    if (!ui.home && pg->graph == GR_EVENTS)      /* AUTOMATION: + ADD on the SEQ cursor's step */
        ev_enter();
#if FELUCCA_UNLEASHED
    if (!ui.home && pg->graph == GR_FILES)
        fs1_ui_ensure_scan();
    sgen_prev_audition = (!ui.home && (pg->graph == GR_GEN || pg->graph == GR_GEN2 || pg->graph == GR_GEN3 || pg->graph == GR_GEN4)) ? 1u : 0u;
#endif
    if (!ui.home && lock_page_ok(ui.page))
        ui.plk_src = (uint8_t)(ui.page + 1u);
    song.seq_mode = !ui.home && pg->fam == FAM_SEQ;
    ui.entry_open = 0;
    ui.hot_t = 0;                                /* clear the previous page's emphasis */
    ui.act = (pg->graph == GR_USER || pg->graph == GR_MORPH) ? 4u : 0u;   /* the save / morph screen ready for OCT+ */
    ui.tl_clean = 0;
    ui.cl_on = 0;
    help_start();
    ui.force = 1;
}

static int step_on(const step_t *st) { return st->time == ST_NOTE && (st->n || st->hit); }
/* 1.5.1 (#199): a step whose CHANCE, RATCH or NUDGE is off its default: marked on the roll and the grid (ui_graph.c).
 * Not VEL: every recorded step has one */
static int step_detailed(const step_t *st)
{
    return step_chance_v(st) != 100u || step_ratchet(st) > 1u || step_nudge(st) != 0;
}

static void step_clear(step_t *st)
{
    st->n = 0;
    st->time = ST_REST;
    st->flags = 0;
    st->vel = 0;
    st->hit = st->acc = 0;
    st->probability = 0;
}

/* LEN (1.5, Discussions #178, #173): a NOTE step's length on the piano roll is the step and the TIE steps after it
 * (inside LEN, no wrap); SEQ > STEP's KNOB 3 on a note sets it (ui_input.c step_edit). Longer: the steps after it
 * become clean TIEs (a REST or an empty step; it stops at the next step holding notes or hits, a REST's kept ones too,
 * which stays, and at LEN);
 * shorter: its last TIEs become RESTs (step_clear). The steps' locks stay. Returns the length it got */
static uint32_t note_len(const track_t *t, uint32_t i)
{
    uint32_t len = (uint32_t)clamp(t->p[P_SLEN], 1, NSTEP), n = 1;
    while (i + n < len && t->step[i + n].time == ST_TIE)
        n++;
    return n;
}
static uint32_t note_set_len(track_t *t, uint32_t i, uint32_t want)
{
    uint32_t len = (uint32_t)clamp(t->p[P_SLEN], 1, NSTEP), n = note_len(t, i);
    for (; n > want && n > 1u; n--)
        step_clear(&t->step[i + n - 1u]);
    for (; n < want && i + n < len && !t->step[i + n].n && !t->step[i + n].hit; n++) {
        step_clear(&t->step[i + n]);
        t->step[i + n].time = ST_TIE;
    }
    return n;
}

/* ------------------------------------------------------- the DRUM grid --- */
/* SEQ > STEP on a DRUM track is the grid: 8 lanes x the 16 steps of a page. The white keys are the
 * steps of the page shown (a tap toggles the selected lane there), black keys 1..8 select the lane (and play
 * it), black key 9 held is ACC (white keys toggle accents, their LEDs show them), black keys 10 / 11 the page
 * down / up. KNOB 1 STEP, 2 LANE, 3 HIT, 4 ACC edit the cursor step. A sound load never converts the
 * steps: the grid shows a step's notes on their lanes (eng_drum.c step_lanes) and an edit makes the lane its
 * own (grid_own). Live recording on a DRUM track writes hits (seq.c rec_note) */
static int grid_on(void) { return !ui.home && !ui.menu && !ui.confirm && cur_page()->graph == GR_ROLL && drum_track(TSEL); }
/* SEQ > DETAIL (1.5.1, Discussion #199; params.c, between STEP and AUTOMATION): a step page as STEP (the cursor, the
 * roll's keys, the grid's lane and page keys), its knobs the cursor step's CHANCE RATCH NUDGE VEL (ui_input.c sd_turn),
 * its panel their lanes (ui_graph.c graph_detail). No state of its own: the page is what says so */
static int detail_on(void)
{
    return !ui.home && !ui.menu && !ui.confirm && cur_page()->scope == SC_STEP && str_eq(cur_page()->title, "DETAIL");
}
/* GLO > SONG (1.2): the white keys A B C D (A3 B3 C4 D4, white places 2..5: seq.c song_key) set the selected cell's slot;
 * they do not sound there, the other keys play as anywhere (seq.c keyboard_block: song.grid 3) */
static int song_keys_on(void) { return !ui.home && !ui.menu && !ui.confirm && !ui.layer && cur_page()->graph == GR_SONG; }

/* black key place p (seq.c key_place) held, 0 = not */
static int black_held(uint32_t p)
{
    uint32_t k;
    for (k = 0; k < 27u; k++)
        if (key_black(k) && key_place(k) == p)
            return (int)(((fm1_in.notes & ~kb_layer) >> k) & 1u);
    return 0;
}

/* lane l of step s from now on is its hit alone: the step's lane notes become hits (nothing sounds different),
 * a note of another pitch on the lane (a low tom 41) becomes the lane's own */
static void grid_own(step_t *s, uint32_t l)
{
    uint32_t k, j = 0;
    step_to_grid(s);
    for (k = 0; k < s->n; k++)
        if (drum_lane(s->note[k]) == l)
            s->hit |= (uint8_t)(1u << l);
        else
            s->note[j++] = s->note[k];
    for (k = j; k < 4u; k++)
        s->note[k] = 0;
    s->n = (uint8_t)j;
}

/* lane l of step i: on 1, off 0, toggled 2 */
static void grid_hit(track_t *t, uint32_t i, uint32_t l, uint32_t on)
{
    step_t *s = &t->step[i % NSTEP];
    uint32_t b = 1u << (l % NLANE);
    if (on == 2u)
        on = !(step_lanes(s) & b);
    if (s->time != ST_NOTE) {                    /* a REST or a TIE: an empty step (nothing to turn off) */
        if (!on)
            return;
        step_clear(s);
        s->time = ST_NOTE;
    }
    grid_own(s, l % NLANE);
    if (on) {
        s->hit |= (uint8_t)b;
    } else {
        s->hit &= (uint8_t)~b;
        s->acc &= (uint8_t)~b;
        if (!s->n && !s->hit)
            step_clear(s);
    }
}

/* the accent of lane l at step i (on 1, off 0, toggled 2); an accent on an empty lane adds the hit */
static void grid_acc(track_t *t, uint32_t i, uint32_t l, uint32_t on)
{
    step_t *s = &t->step[i % NSTEP];
    uint32_t b = 1u << (l % NLANE);
    if (on == 2u)
        on = !(step_accents(s) & b);
    if (on)
        grid_hit(t, i, l, 1);
    if (!(step_lanes(s) & b))
        return;
    grid_own(s, l % NLANE);
    if (s->flags & SF_ACCENT) {                  /* a step accent: each hit's own from now on */
        s->acc |= s->hit;
        s->flags &= (uint8_t)~SF_ACCENT;
    }
    s->acc = (uint8_t)(on ? s->acc | b : s->acc & ~b);
}

/* SEQ cursor: wraps inside the pattern length, the bank follows, a step entry ends */
static void cursor_set(int32_t c)
{
    int32_t len = TSEL->p[P_SLEN] > 0 ? TSEL->p[P_SLEN] : 1;
    ui.cursor = (uint16_t)((c % len + len) % len);
    ui.bank = (uint8_t)(ui.cursor / 16u);
    ui.entry_open = 0;
}

static void cursor_fix(void)                           /* LEN got shorter: onto the last step & clamp bank */
{
    int32_t len = TSEL->p[P_SLEN] > 0 ? TSEL->p[P_SLEN] : 1;
    uint32_t max_bank = (uint32_t)((len - 1) / 16);
    if (ui.cursor >= (uint32_t)len)
        cursor_set(len - 1);
    if (ui.bank > max_bank)
        ui.bank = (uint8_t)max_bank;
}

/* COLOR's value v (the menu, the editor): a built-in palette, or CUSTOM when one is stored */
static void palette_choose(uint32_t v)
{
    if (v >= palette_n())                              /* (CUSTOM with none stored: nothing changes) */
        return;
    if (v >= NPALETTES) {
        ui_cpal_flags |= CPAL_ACTIVE;
    } else {
        ui_cpal_flags &= (uint8_t)~CPAL_ACTIVE;
        settings.palette = v;
    }
    palette_apply();
    ui.force = 1;
}

/* SEQ > STEP / DETAIL follows the play position (1.6, #242, Discussion #238): a melodic pattern longer than the 16
 * steps on the screen shows the bank the playhead is in while the transport plays (ui.bank only: the cursor, the
 * pattern and the saved project are untouched; DRUM's grid keeps its bank, its keys edit what the grid shows). The
 * roll is left alone ("held") from the moment a knob moves the cursor or edits the cursor's step, or step entry has the
 * keys: the bank goes back to the cursor's, so what is being edited stays on the screen. Following starts again after
 * FOLLOW_MS without that, or once the playhead has gone one pass round the pattern, whichever is first. The transport
 * stopped, another track, or the roll left: nothing held any more */
#define FOLLOW_MS 3000u
static struct {
    uint32_t t;                                        /* fm1_ms of the last touch of the cursor's step */
    uint16_t prev, steps;                              /* the playhead at the last poll, the steps it has gone since */
    uint8_t hold;
} follow;

static void follow_hold(void)
{
    follow.hold = 1;
    follow.t = fm1_ms;
    follow.prev = TSEL->seq_idx;
    follow.steps = 0;
    ui.bank = (uint8_t)(ui.cursor / 16u);
}

/* every pass of ui_input() */
static void follow_poll(void)
{
    uint32_t len = (uint32_t)TSEL->p[P_SLEN], want;
    /* Follow live playhead bank across HOME, DRUM, and ALL SEQ pages (up to 1024 steps). */
    if (!song.playing || ui.menu || ui.confirm) {
        follow.hold = 0;
        return;
    }
    if (len <= 16u)
        return;
    if (ui.entry_open)                                 /* step entry has the keys: stay at the cursor */
        follow_hold();
    if (follow.hold) {
        uint32_t idx = TSEL->seq_idx;
        follow.steps = (uint16_t)(follow.steps + (idx + len - follow.prev) % len);
        follow.prev = (uint16_t)idx;
        if (fm1_ms - follow.t < FOLLOW_MS && follow.steps < len)
            return;
        follow.hold = 0;
    }
    want = TSEL->seq_idx / 16u;
    if (want * 16u < len && want != ui.bank)
        ui.bank = (uint8_t)want;
}

static void note_name(char *b, uint32_t n)
{
    str_cpy(b, N_NOTE[n % 12u], 4);
    fmt_int(b + str_len(b), (int32_t)(n / 12u) - 1);
}

/* a page button tapped (1.2, Discussion #153: SEQ STEP <-> AUTOMATION, GLO SONG (its only page: GLOBAL became HOME's
 * CLOCK, SYSTEM went to the MENU), SAVE USER -> PRESETS -> PHRASES -> PROJECT -> TOOLS (1.5, #173: PRESETS second; up
 * to 1.4.1 the last); HOME: home_tap). From another
 * family the family's page shown last (SAVE: USER); one that is not the family's any more (a page that moved, as GLOBAL
 * and SYSTEM in 1.2), or not shown for this track, gives the family's first */
#if FELUCCA_UNLEASHED
static uint8_t ul_phr_auto_prev = 0u; /* v5.41: OFF by default (user preference) */
static uint8_t ul_phr_genre = 0u;     /* 0=ALL, 1..8=UL_PHRASE_GENRES[0..7], 9=USER */
static void ul_phr_preview_stop(void);
static void ul_phr_preview_start(uint32_t ti, uint32_t pat_idx);
static void ul_phr_preview_toggle(uint32_t ti, uint32_t pat_idx);
static uint32_t pat_genre_of(uint32_t global_idx);
static uint32_t pat_filt_count(void);
static uint32_t pat_filt_idx(uint32_t filt_pos);
static uint32_t pat_pick_global(void);
#endif
static void open_family(uint32_t fam)
{
    if (!ui.home && cur_page()->fam == fam) {          /* same button again: next page */
        uint32_t n, i = ui.page;
        for (n = 0; n < NPAGES; n++) {
            i = (i + 1u) % NPAGES;
            if (PAGES[i].fam == fam && page_visible(i)) break;
        }
        ui.page = (uint8_t)i;
    } else if (fam == FAM_SAVE) {
        uint32_t i = ui.fam_last[FAM_SAVE];
        if (i && i < NPAGES && PAGES[i].fam == FAM_SAVE && page_visible(i)) {
            ui.page = (uint8_t)i;
        } else {
            for (i = 0; i < NPAGES; i++)
                if (PAGES[i].graph == GR_USER) break;
            ui.page = (uint8_t)i;
        }
    } else {
        uint32_t i = ui.fam_last[fam];
        ui.page = (uint8_t)(i && i < NPAGES && PAGES[i].fam == fam && page_visible(i) ? i : page_first(fam));
    }
    ui.fam_last[fam] = ui.page;
    ui.home = 0;
#if FELUCCA_UNLEASHED
    if (cur_page()->graph != GR_PATS)
        ul_phr_preview_stop();
#endif
    page_entered();
}

static void go_home(void)
{
    ui.home = 1;
    ui.plk_src = 0;                              /* (parameter locks: HOME's four) */
    ui.entry_open = 0;
    ui.hot_t = 0;
    song.seq_mode = 0;
#if FELUCCA_UNLEASHED
    sgen_prev_audition = 0u;
    ul_phr_preview_stop();
#endif
    ui.force = 1;
    help_start();
}

/* HOME tapped (1.2): HOME -> MIXER (up to 1.1.5 GLO's first page) -> CLOCK (up to 1.1.5 GLO > GLOBAL) -> HOME; from any
 * other page HOME. HOME's pages are FAM_TRK's, in PAGES order, always from the first (none remembered). Held: the menu
 * (ui_input) */
static void home_tap(void)
{
    uint32_t i = ui.page + 1u;
    if (ui.home) {
        ui.fam_last[FAM_TRK] = 0;                     /* (open_family: the family's first, the MIXER) */
        open_family(FAM_TRK);
    } else if (cur_page()->fam == FAM_TRK && i < NPAGES && PAGES[i].fam == FAM_TRK) {
        open_family(FAM_TRK);                         /* (on HOME's page again: the next one) */
    } else {
        go_home();
    }
}

/* MENU > CONTROL > SELECT PAGE (1.5.5, Discussion #188): the SELECT knob steps the pages of the family shown, a detent
 * each: right as a tap of the family's button does, left back, round (the pages that show for the track's engine);
 * HOME, MIXER and CLOCK are one round, as HOME's taps go. A family of one page (GLO's SONG) stays */
static void page_turn(int32_t dir)
{
    uint32_t fam = ui.home ? (uint32_t)FAM_TRK : cur_page()->fam, i, m = 0, at = 0;
    uint8_t ring[NPAGES + 1u];                          /* the round: page indices, 0xFF HOME */
    if (fam == FAM_TRK)
        ring[m++] = 0xFFu;
    for (i = 0; i < NPAGES; i++)
        if (PAGES[i].fam == fam && page_visible(i)) {
            if (!ui.home && i == ui.page)
                at = m;
            ring[m++] = (uint8_t)i;
        }
    if (m < 2u)
        return;
    i = ring[(at + (dir > 0 ? 1u : m - 1u)) % m];
    if (i == 0xFFu) {
        go_home();
        return;
    }
    ui.page = (uint8_t)i;
    ui.fam_last[fam] = ui.page;
    ui.home = 0;
#if FELUCCA_UNLEASHED
    if (cur_page()->graph != GR_PATS)
        ul_phr_preview_stop();
#endif
    page_entered();
}

/* ------------------------------------------------------- track setup --- */
static int seq_is_empty(const track_t *t)
{
    uint32_t i;
    for (i = 0; i < NSTEP; i++)
        if (t->step[i].n || t->step[i].hit)
            return 0;
    return 1;
}

/* One-step UNDO of a load. A sound load (a factory or user preset, an engine jump, TOOLS INIT, the
 * editor's PRESET / G_ENGSEL / UP_LOAD) changes the sound only; a pattern load (SAVE > PHRASES) changes
 * the steps and the pattern parameters only. Each first copies the track as it was; SAVE held 0.7 s
 * swaps back what the loads changed (held again: the loads again), so steps recorded after a sound
 * load, or a sound edited after a pattern load, stay as they are. One copy for all tracks: the last
 * load wins. Loads in a row on one track with nothing changed in between (the PRESETS knob through the
 * list, one pattern after the other, an editor audition) keep the copy from before the first, so the
 * undo goes back past the whole browse. Not snapshotted: power-on, projects.
 * 1.1.5: a lock or automation edit by hand (a step held and a knob turned, a step's locks cleared, SEQ > AUTOMATION)
 * takes the copy too (UNDO_MOT: SAVE held puts the track's motion back, the sound and the steps stay; motion_undo_take).
 * A sound load keeps the track's motion on the parameters every engine has (load_end, motion.c motion_sound_loaded);
 * a pattern load drops it all (the steps it was on are gone) */
enum { UNDO_SOUND = 1, UNDO_PAT = 2, UNDO_MOT = 4 };
static struct {
    uint8_t trk;                 /* track + 1, 0 = nothing to undo */
    uint8_t keep;                /* the track is as the last load left it (undo.after): a next load keeps the copy */
    uint8_t what;                /* UNDO_SOUND | UNDO_PAT: what the loads since the copy changed (undo_swap) */
    uint8_t eng, preset, user, patn;
    uint8_t fm6_slot;            /* the track's FM6 patch and its SLOT (eng_fm6.c): an edited or a project's */
    uint8_t fm6[FP_SIZE + 1u];   /* patch is the track's own, not a factory one */
    int16_t p[P_COUNT];
    step_t step[NSTEP];
    motion_store_t motion_backup; /* one track only, swaps with the shared event pool on undo */
    uint32_t after;              /* track_sig right after the last load */
    uint32_t pat;                /* pat_sig[] of the copy */
    uint32_t from_h;             /* pat_from_h[], pat_from[] of the copy (the header's slot letter) */
    uint8_t from;
    uint32_t t_ms;               /* time of the last load (the editor's SETs after it belong to it) */
} undo __attribute__((section(".pool")));   /* (main loop only: off the audio code's .bss) */
static uint8_t undo_depth;       /* loads nest (an engine jump loads its first preset): the outer one counts;
                                  * felucca_init / project_load raise it to take no copy at all */
static uint32_t pat_sig[NTRK];   /* steps_sig of the pattern the last pattern load put into each track: such
                                  * steps, untouched, are replaced by the next pattern without asking */
static uint8_t pat_last[NTRK];   /* that pattern's list index + 1, 0 = none */
/* the header's slot letter (ui_draw.c head_slot): the PROJECT slot each track's working pattern came from (the last
 * PROJECT load or save: 1..4 = A..D; 0 none: power-on, a PHRASES pattern, the editor's restore) and pat_from_sig() of
 * it then: an edit since shows the letter with a mark */
static uint8_t pat_from[NTRK];
static uint32_t pat_from_h[NTRK];
static uint8_t load_from;        /* a sound load (the outer one): the engine before it (load_end) */
static uint8_t load_mo;          /* .. the track's motion paused while the sound changes: bit 0 set, bit 1 it was ON */

static uint32_t fnv(uint32_t h, const void *p, uint32_t n)
{
    const uint8_t *b = (const uint8_t *)p;
    while (n--)
        h = (h ^ *b++) * 16777619u;
    return h;
}
static uint32_t steps_sig(const track_t *t) { return fnv(2166136261u, t->step, sizeof t->step); }
static uint32_t track_sig(const track_t *t)      /* the sound (an FM6 track's patch too), the steps */
{
    uint8_t id[3] = {t->eng_req, t->preset, t->user};
    uint32_t h = fnv(fnv(steps_sig(t), t->p, sizeof t->p), id, 3), k = trk_index(t);
    h = fnv(h, fm6_patch[k], sizeof fm6_patch[k]); /* (a patch the editor sent between two loads) */
    for (uint32_t j = 0; j < motion.count; j++)
        if ((motion.event[j].place >> 6) == k) h = fnv(h, &motion.event[j], sizeof motion.event[j]);
    return h ^ ((motion.on >> k) & 1u);
}
static uint32_t motion_sig(const track_t *t)     /* the track's motion only (the sound moves while it plays) */
{
    uint32_t h = 2166136261u, k = trk_index(t);
    for (uint32_t j = 0; j < motion.count; j++)
        if ((motion.event[j].place >> 6) == k) h = fnv(h, &motion.event[j], sizeof motion.event[j]);
    return h ^ ((motion.on >> k) & 1u);
}
/* the track's pattern as a song plays it from a slot: the steps, LEN DIV SWING GATE, QUANTIZE, the automation (the
 * editable ones: while a song plays the header shows the section's slot instead) */
static uint32_t pat_from_sig(const track_t *t)
{
    int16_t q = t->p[P_SQNT];
    uint32_t h = fnv(fnv(steps_sig(t), &t->p[P_SLEN], 4u * sizeof t->p[0]), &q, sizeof q);
    return h ^ motion_sig(t);
}
static void pat_from_set(uint32_t slot)             /* every track's pattern is slot's now (1..4), 0 none */
{
    for (uint32_t k = 0; k < NTRK; k++) {
        pat_from[k] = (uint8_t)slot;
        pat_from_h[k] = pat_from_sig(&trk[k]);
    }
}

/* load_begin, the copy taken: a pattern load drops the track's motion (its steps go); a sound load pauses it (PLAY
 * OFF while the sound changes under it) and load_end keeps what still means the same (motion_sound_loaded) */
static void load_motion_hold(track_t *t, uint32_t what)
{
    if (what & UNDO_PAT) {
        motion_reset(t);
        load_mo = 0;
        return;
    }
    load_from = t->eng_req;
    load_mo = (uint8_t)(1u | (motion_enabled(t) ? 2u : 0u));
    motion_set_enabled(t, 0);
}

/* MOMENTARY (ui_input.c mom_turn: LFO held, the knobs' changes go back when it is let go): the values turned, where
 * they are (a track's p[], song.g[]) and what they were. In the main loop's pool (no .bss) */
#define MOM_N 8u
static struct {
    uint8_t n;                                    /* values held, 0 = none */
    int16_t *vp[MOM_N];
    int16_t v[MOM_N];
} mom __attribute__((section(".pool")));
static void mom_restore(void)                     /* LFO let go: every value back */
{
    while (mom.n) {
        mom.n--;
        *mom.vp[mom.n] = mom.v[mom.n];
    }
}
static void mom_back(const track_t *t)            /* a sound load into t (0: a project): its values back first */
{
    uint32_t i, k = 0;
    for (i = 0; i < mom.n; i++)
        if (!t || (mom.vp[i] >= t->p && mom.vp[i] < t->p + P_COUNT) || (mom.vp[i] >= song.g && mom.vp[i] < song.g + G_COUNT)) {
            *mom.vp[i] = mom.v[i];                /* (a global: back too, before the load's undo copy) */
        } else {
            mom.vp[k] = mom.vp[i];
            mom.v[k++] = mom.v[i];
        }
    mom.n = (uint8_t)k;
}
#if FELUCCA_UNLEASHED
static struct {
    ul_duell_trk_t duell;
    ul_ins2_cfg_t ins2;
    ul_p6_cfg_t p6;
    ul_fumi_trk_t fumi;
    ul_skiff_trk_t sk;
    int8_t crv_filt;
    lfo2_cfg_t lfo2;
    uint8_t trk_init;
    uint16_t ext_lib;
} ul_undo_ext __attribute__((section(".pool")));

typedef struct {
    uint8_t valid;
    uint8_t eng_req, preset, user, trk_init;
    uint16_t ext_lib;
    int16_t p[P_COUNT];
    ul_duell_trk_t duell;
    ul_ins2_cfg_t ins2;
    ul_p6_cfg_t p6;
    ul_fumi_trk_t fumi;
    ul_skiff_trk_t sk;
    int8_t crv_filt;
    lfo2_cfg_t lfo2;
    ul_dual_trk_t dual;
    ul_ins2_cfg_t ins3;
    ul_voc_trk_t voc;
    ul_smod_slot_t smat[UL_SMAT_SLOTS];
    ul_ar_trk_t ar;
    ul_mseg_t mseg;
    ul_xyz_trk_t xyz;
    uint8_t fm6[FP_SIZE];
    uint8_t fm6_slot;
#ifdef UNLEASHED_UL_VOXPRO_STATE_H
    ul_vxp2_cfg_t vxp2;
#endif
#ifdef UNLEASHED_UL_HYPER8_STATE_H
    ul_h8_trk_t h8;
#endif
#ifdef UNLEASHED_VAPRO_DSP_DONE
    ul_vapro_cfg_t vapro;
#endif
#ifdef UNLEASHED_UL_SURGE2_STATE_H
    ul_sx2_cfg_t sx2;
    uint8_t sx2_active;
#endif
#ifdef UNLEASHED_UL_FAUNA2_STATE_H
    ul_fna2_cfg_t fna2;
#endif
    int16_t g_fx[G_DRREV - G_CRATE + 1];
} ul_preset_base_t;

static ul_preset_base_t ul_preset_base[NTRK] __attribute__((section(".pool")));
static uint8_t ul_base_skip;

static uint32_t ext_lib_of(const track_t *t)
{
    uint32_t ti = trk_index(t) % NTRK, idx;
    const ul_ulp1_rec_t *r;
    if (user_of(t) < UP_SLOTS || trk_init_flag[ti] || !trk_ext_lib[ti])
        return 0xFFFFFFFFu;
    idx = (uint32_t)trk_ext_lib[ti] - 1u;
    r = fs1_lib_rec(idx);
    if (!r || r->engine != (t->eng_req % NENGINES))
        return 0xFFFFFFFFu;
    return idx;
}

static uint32_t fs1_row_lib_idx(uint32_t idx, uint32_t cnt)
{
    uint32_t li, j = 0u;
    const ul_ulp1_rec_t *lr;
    const ul_lib_meta_t *lm;
    const char *unm, *lnm;
    if (!fs1_ui_bank_open() || idx == 0u || idx >= cnt || cnt != 1u + fs1_lib_count())
        return 0xFFFFFFFFu;
    li = idx - 1u;
    lr = fs1_lib_rec(li);
    lm = fs1_lib_meta(li);
    if (!lr)
        return 0xFFFFFFFFu;
    unm = fs1_ui_name(idx);
    lnm = (lm && lm->full_name[0]) ? lm->full_name : (lr->name[0] ? lr->name : "PRESET");
    while (j < 23u && unm[j] && lnm[j] && unm[j] == lnm[j])
        j++;
    return (unm[j] == 0 && (lnm[j] == 0 || j == 23u)) ? li : 0xFFFFFFFFu;
}

#if FELUCCA_UNLEASHED
static int ul_mut_has_active_mutation(uint32_t ti);
static void ul_mut_on_reset(uint32_t ti, int restore_arp);
static uint32_t ul_home_slot_param(uint32_t slot8, track_t **out_trk, int *out_is_lvl);
#endif
static void ul_preset_base_capture(const track_t *t)
{
    uint32_t ti = trk_index(t) % NTRK, k;
    ul_preset_base_t *b = &ul_preset_base[ti];
    memcpy(b->p, t->p, sizeof b->p);
    b->eng_req = t->eng_req;
    b->preset = t->preset;
    b->user = t->user;
    b->trk_init = trk_init_flag[ti];
    b->ext_lib = trk_ext_lib[ti];
    b->duell = ul_ext.duell[ti];
    b->ins2 = ul_ext.ins2[ti];
    b->p6 = ul_ext.p6[ti];
    b->fumi = ul_ext.fumi[ti];
    b->sk = ul_ext.sk[ti];
    b->crv_filt = crv_filt[ti];
    b->lfo2 = lfo2_cfg[ti];
    b->dual = ul_dual_cfg[ti];
    b->ins3 = ul_ins3[ti];
    b->voc = ul_voc_cfg[ti];
    memcpy(b->smat, ul_smat[ti], sizeof b->smat);
    b->ar = ul_ar_cfg[ti];
    b->mseg = ul_mseg_cfg[ti];
    b->xyz = ul_xyz_cfg[ti];
    memcpy(b->fm6, fm6_patch[ti], FP_SIZE);
    b->fm6_slot = fm6_slot[ti];
#ifdef UNLEASHED_UL_VOXPRO_STATE_H
    b->vxp2 = ul_vxp2_cfg[ti];
#endif
#ifdef UNLEASHED_UL_HYPER8_STATE_H
    b->h8 = ul_h8_cfg[ti];
#endif
#ifdef UNLEASHED_VAPRO_DSP_DONE
    b->vapro = ul_vapro_cfg[ti];
#endif
#ifdef UNLEASHED_UL_SURGE2_STATE_H
    b->sx2 = ul_sx2_cfg[ti];
    b->sx2_active = ul_sx2_active[ti];
#endif
#ifdef UNLEASHED_UL_FAUNA2_STATE_H
    b->fna2 = ul_fna2_cfg[ti];
#endif
    for (k = G_CRATE; k <= G_DRREV; k++)
        b->g_fx[k - G_CRATE] = song.g[k];
    b->valid = 1u;
    if (!ul_base_skip)
        ul_mut_on_reset(ti, 0);
    ul_qr_post_load = ul_preset_base_capture;
}
#endif

static void load_begin(track_t *t, uint32_t what)
{
    uint32_t i = trk_index(t);
    if (what & UNDO_SOUND) {
        mom_back(t);                              /* (MOMENTARY: the sound as it was, then the load) */
        drum_mute[i] = 0;                         /* (1.4.1: the lanes' mutes go with the sound) */
    }
    if (undo_depth++)
        return;
    motion_restore(t);
    if (undo.keep && undo.trk == i + 1u && !(undo.what & UNDO_MOT) && track_sig(t) == undo.after) {
        undo.what |= (uint8_t)what;               /* browsing on: the copy from before the first load stays */
        load_motion_hold(t, what);
        return;
    }
    undo.trk = (uint8_t)(i + 1u);
    undo.what = (uint8_t)what;
    undo.eng = t->eng_req;
    undo.preset = t->preset;
    undo.user = t->user;
    memcpy(undo.p, t->p, sizeof undo.p);
    memcpy(undo.step, t->step, sizeof undo.step);
    memcpy(undo.fm6, fm6_patch[i], FP_SIZE);
    undo.fm6_slot = fm6_slot[i];
    undo.pat = pat_sig[i];
    undo.from = pat_from[i];
    undo.from_h = pat_from_h[i];
    undo.patn = pat_last[i];
#if FELUCCA_UNLEASHED
    ul_undo_ext.duell = ul_ext.duell[i];
    ul_undo_ext.ins2 = ul_ext.ins2[i];
    ul_undo_ext.p6 = ul_ext.p6[i];
    ul_undo_ext.fumi = ul_ext.fumi[i];
    ul_undo_ext.sk = ul_ext.sk[i];
    ul_undo_ext.crv_filt = crv_filt[i];
    ul_undo_ext.lfo2 = lfo2_cfg[i];
    ul_undo_ext.trk_init = trk_init_flag[i];
    ul_undo_ext.ext_lib = trk_ext_lib[i];
#endif
    motion_snapshot_track(t, &undo.motion_backup);
    load_motion_hold(t, what);
}

static void load_end(track_t *t)
{
    if (--undo_depth)
        return;
    if (load_mo & 1u) {                           /* a sound load: the motion on the common parameters stays */
        (void)motion_sound_loaded(t, load_from, t->eng_req);
        if ((load_mo & 2u) && motion_count(t))
            motion_set_enabled(t, 1);
        load_mo = 0;
#if FELUCCA_UNLEASHED
        ul_duell_reset_macros(trk_index(t));
        if (!ul_base_skip)
            ul_preset_base_capture(t);
#endif
    }
    motion_rebase(t);
#if FELUCCA_UNLEASHED
    if (!(load_mo & 1u))
        ul_duell_reset_macros(trk_index(t));
#endif
    undo.after = track_sig(t);
    undo.keep = 1;
    undo.t_ms = fm1_ms;
}

/* the editor's SET right after a load on the selected track (an audition: G_ENGSEL, then the patch's
 * values): part of that load, the copy from before it stays */
static void load_extend(track_t *t)
{
    if (undo.keep && undo.trk == trk_index(t) + 1u && !(undo.what & UNDO_MOT) && fm1_ms - undo.t_ms < 1500u) {
        undo.after = track_sig(t);
        undo.t_ms = fm1_ms;
    }
}

/* 1.1.5: a lock / automation edit by hand on track t is about to happen: the undo copy of the track as it is (as
 * ui_tools.c tl_undo_take, UNDO_MOT: the swap puts back its motion only). A knob turned on (the same tag, not 0:
 * the same knob of the same gesture), on the same track, nothing else changed and less than 1.5 s apart, shares the
 * copy from before its first detent; tag 0 (an add, a delete, a clear, a kind) always takes its own.
 * motion_undo_done after each */
static uint32_t undo_mot_tag;
/* what an edit's copy compares (undo.after): the motion; with the steps (UNDO_PAT: step_undo_take) the steps too */
static uint32_t edit_sig(const track_t *t) { return undo.what & UNDO_PAT ? motion_sig(t) ^ steps_sig(t) : motion_sig(t); }
static void edit_undo_take(track_t *t, uint32_t tag, uint32_t what)
{
    uint32_t i = trk_index(t);
    if (tag && tag == undo_mot_tag && undo.keep && undo.trk == i + 1u && undo.what == what &&
        edit_sig(t) == undo.after && fm1_ms - undo.t_ms < 1500u)
        return;
    undo_mot_tag = tag;
    undo.trk = (uint8_t)(i + 1u);
    undo.what = (uint8_t)what;
    undo.eng = t->eng_req;
    undo.preset = t->preset;
    undo.user = t->user;
    memcpy(undo.p, t->p, sizeof undo.p);
    memcpy(undo.step, t->step, sizeof undo.step);
    memcpy(undo.fm6, fm6_patch[i], FP_SIZE);
    undo.fm6_slot = fm6_slot[i];
    undo.pat = pat_sig[i];
    undo.from = pat_from[i];
    undo.from_h = pat_from_h[i];
    undo.patn = pat_last[i];
    motion_snapshot_track(t, &undo.motion_backup);
    undo.keep = 0;
}
static void motion_undo_take(track_t *t, uint32_t tag) { edit_undo_take(t, tag, UNDO_MOT); }
/* 1.2: a step's CHANCE / RATCH edited on SEQ > AUTOMATION (ui_events.c): the swap puts back the steps (and LEN DIV
 * SWING GATE, as copied) and the motion, the sound stays. motion_undo_done after each, as for a lock */
static void step_undo_take(track_t *t, uint32_t tag) { edit_undo_take(t, tag, UNDO_MOT | UNDO_PAT); }
static void motion_undo_done(track_t *t)
{
    undo.after = edit_sig(t);
    undo.keep = 1;
    undo.t_ms = fm1_ms;
}

static int param_kept(uint32_t i);

/* SAVE held: what the loads changed (undo.what) and the copy change places, so held again = the loads
 * again. The sound: engine, preset and its parameters (not param_kept); the pattern: the steps and LEN
 * DIV SWING GATE. The mix (LEVEL PAN MUTE) stays: no load changes it */
static void undo_swap(void)
{
    track_t *t;
    uint32_t i;
    char b[16] = {'T', 0, ' ', 0};
    if (!undo.trk) {
#if FELUCCA_UNLEASHED
        if (ul_mut_undo_avail(song.sel)) {
            ul_mut_undo();
            return;
        }
#endif
        ui_message("NOTHING TO UNDO");
        return;
    }
    t = &trk[(undo.trk - 1u) % NTRK];
    motion_restore(t);
    motion_store_t current_motion;
    motion_snapshot_track(t, &current_motion);
    if (motion_replace_track(t, &undo.motion_backup) != 0) {
        ui_message("AUTOMATION FULL");
        return;
    }
    undo.motion_backup = current_motion;
    fm1_irq_off();                                /* the audio ISR must not see half a sound */
    if (undo.what & UNDO_SOUND) {
        uint8_t e = t->eng_req, pr = t->preset, u = t->user;
        panic_req |= (uint8_t)(1u << trk_index(t));
        t->eng_req = undo.eng;
        t->preset = undo.preset;
        t->user = undo.user;
        undo.eng = e;
        undo.preset = pr;
        undo.user = u;
        for (i = 0; i < P_COUNT; i++)
            if (!param_kept(i)) {
                int16_t v = t->p[i];
                t->p[i] = undo.p[i];
                undo.p[i] = v;
            }
#if FELUCCA_UNLEASHED
        {
            uint32_t ti = trk_index(t);
            ul_duell_trk_t d = ul_ext.duell[ti];
            ul_ins2_cfg_t ins = ul_ext.ins2[ti];
            ul_p6_cfg_t p6 = ul_ext.p6[ti];
            ul_fumi_trk_t fm = ul_ext.fumi[ti];
            ul_skiff_trk_t sk = ul_ext.sk[ti];
            int8_t cf = crv_filt[ti];
            lfo2_cfg_t l2 = lfo2_cfg[ti];
            uint8_t inf = trk_init_flag[ti];
            uint16_t exl = trk_ext_lib[ti];
            ul_ext.duell[ti] = ul_undo_ext.duell;
            ul_ext.ins2[ti] = ul_undo_ext.ins2;
            ul_ext.p6[ti] = ul_undo_ext.p6;
            ul_ext.fumi[ti] = ul_undo_ext.fumi;
            ul_ext.sk[ti] = ul_undo_ext.sk;
            crv_filt[ti] = ul_undo_ext.crv_filt;
            lfo2_cfg[ti] = ul_undo_ext.lfo2;
            trk_init_flag[ti] = ul_undo_ext.trk_init;
            trk_ext_lib[ti] = ul_undo_ext.ext_lib;
            ul_undo_ext.duell = d;
            ul_undo_ext.ins2 = ins;
            ul_undo_ext.p6 = p6;
            ul_undo_ext.fumi = fm;
            ul_undo_ext.sk = sk;
            ul_undo_ext.crv_filt = cf;
            ul_undo_ext.lfo2 = l2;
            ul_undo_ext.trk_init = inf;
            ul_undo_ext.ext_lib = exl;
        }
#endif
    }
    if (undo.what & UNDO_PAT) {
        uint32_t ps = pat_sig[trk_index(t)];
        uint8_t pn = pat_last[trk_index(t)];
        pat_sig[trk_index(t)] = undo.pat;
        undo.pat = ps;
        pat_last[trk_index(t)] = undo.patn;
        undo.patn = pn;
        pn = pat_from[trk_index(t)];
        ps = pat_from_h[trk_index(t)];
        pat_from[trk_index(t)] = undo.from;
        pat_from_h[trk_index(t)] = undo.from_h;
        undo.from = pn;
        undo.from_h = ps;
        for (i = P_SLEN; i <= P_SGATE; i++) {
            int16_t v = t->p[i];
            t->p[i] = undo.p[i];
            undo.p[i] = v;
        }
        for (i = 0; i < NSTEP; i++) {
            step_t s = t->step[i];
            t->step[i] = undo.step[i];
            undo.step[i] = s;
        }
    }
    fm1_irq_on();
    if (undo.what & UNDO_SOUND) {                 /* FM6: the track's patch as it was (edited, a project's, a
                                                   * converted DIGITAL sound), not a factory one */
        uint32_t tr = trk_index(t);
        uint8_t v[FP_SIZE + 1u], sl = fm6_slot[tr];
        memcpy(v, fm6_patch[tr], FP_SIZE);
        fm6_set_patch(tr, undo.fm6);
        fm6_slot[tr] = undo.fm6_slot;             /* (fm6_poll: the patch stays) */
        fm6_own_ok &= (uint8_t)~(1u << tr);
        memcpy(undo.fm6, v, FP_SIZE);
        undo.fm6_slot = sl;
    }
    undo.keep = 0;                                /* the next load copies the track as it is now */
    if (t == TSEL)
        sync_reload = 1;
    b[1] = (char)('1' + trk_index(t));             /* (1.8: and what came back) */
    str_cpy(b + 3, undo.what & UNDO_SOUND ? (undo.what & UNDO_PAT ? "SOUND+STEPS" : "SOUND") :
            undo.what & UNDO_PAT ? "STEPS" : "AUTO", sizeof b - 3u);
    ui_say("UNDO/REDO ", b);
    ui.force = 1;
}

/* a 16-step pattern (PATTERNS[] format, user presets too) into steps 1..16, the rest empty, LEN 16 */
static void load_pat16(track_t *t, const uint8_t *note, const uint8_t *flags)
{
    uint32_t i;
    for (i = 0; i < NSTEP; i++) {
        step_t *s = &t->step[i];
        uint8_t n = i < 16u ? note[i] : 0, fl = i < 16u ? flags[i] : 0;
        s->note[0] = n;
        s->n = n ? 1 : 0;
        s->time = (fl & 4u) ? ST_TIE : n ? ST_NOTE : ST_REST;
        s->flags = n ? (fl & (SF_ACCENT | SF_SLIDE | SF_RATCH)) : 0;
        s->vel = n ? 96 : 0;
        s->hit = s->acc = 0;
        s->probability = 0;
        if (drum_track(t))                           /* a DRUM track: the lanes' notes as its grid */
            step_to_grid(s);
    }
    t->p[P_SLEN] = 16;
}

/* a 16-step drum grid (user presets of version 3: lane hits, their accents) into steps 1..16, the rest empty,
 * LEN 16 */
static void load_grid16(track_t *t, const uint8_t *hit, const uint8_t *acc)
{
    uint32_t i;
    for (i = 0; i < NSTEP; i++) {
        step_t *s = &t->step[i];
        step_clear(s);
        if (i < 16u && hit[i]) {
            s->time = ST_NOTE;
            s->hit = hit[i];
            s->acc = acc[i] & hit[i];
        }
    }
    t->p[P_SLEN] = 16;
}

static void track_defaults_steps(track_t *t)
{
    uint32_t i;
    motion_reset(t);
    for (i = 0; i < NSTEP; i++)
        step_clear(&t->step[i]);
}

/* SAVE > PHRASES: the factory patterns (PATTERNS[], "01".."13"), then the used user presets that hold
 * one ("U07"): list index n. Loading one replaces the track's steps 1..16 (the rest cleared) and LEN;
 * a user preset's pattern brings its stored LEN (at most 16), DIV, SWING and GATE too. The notes are
 * loaded as they are: the patterns are written for the register of their kind of sound, DRUM and
 * SLICE patterns are drum and slice numbers, and SCL TRANS / OCT transpose what plays */
#if FELUCCA_UNLEASHED
#include "unleashed/ul_seq_phrases.h"
static void load_ul_phrase(track_t *t, uint32_t idx)
{
    uint32_t i, e, s;
    if (idx >= N_UL_SEQ_PHRASES) return;
    const ul_seq_phrase_t *ph = &UL_SEQ_PHRASES[idx];
    for (i = 0u; i < NSTEP; i++)
        step_clear(&t->step[i]);
    for (e = 0u; e < ph->nev; e++) {
        const ul_seq_ev_t *ev = &ph->ev[e];
        if ((uint32_t)ev->step >= NSTEP) continue;
        step_t *st = &t->step[ev->step];
        uint32_t cnt = 0u, k;
        for (k = 0u; k < 4u; k++) {
            if (ev->n[k] > 0u && ev->n[k] <= 127u) {
                st->note[cnt++] = ev->n[k];
            }
        }
        if (cnt == 0u) continue;
        st->n = (uint8_t)cnt;
        st->time = ST_NOTE;
        st->vel = ev->vel ? ev->vel : 100u;
        st->flags = ev->flags;
        for (s = 1u; s < ev->dur && (ev->step + s) < ph->len; s++) {
            step_t *ts = &t->step[ev->step + s];
            if (ts->time == ST_REST) {
                ts->time = ST_TIE;
                ts->n = st->n;
                for (k = 0u; k < st->n; k++) ts->note[k] = st->note[k];
            }
        }
    }
    if (drum_track(t)) {
        for (i = 0u; i < ph->len && i < NSTEP; i++)
            step_to_grid(&t->step[i]);
    }
    /* Strictly NEVER modifies engine, preset, sound params, FX, LFOs, envelopes, or SMAT */
    t->p[P_SLEN]   = (int16_t)ph->len;
    t->p[P_SDIV]   = (int16_t)ph->div;
    t->p[P_SSWING] = (int16_t)ph->swing;
    t->p[P_SGATE]  = (int16_t)ph->gate;
}
#endif

static uint32_t pat_count(void)
{
#if FELUCCA_UNLEASHED
    return NPATTERNS + N_UL_SEQ_PHRASES + up_pat_count() + ul_usr_phr_count();
#else
    return NPATTERNS + up_pat_count();
#endif
}

static void pat_label(uint32_t n, char *tag, char *name)   /* tag: 4 bytes ("01", "L1", "U07", "P01"), name: UL_PNAME_MAX */
{
    if (n < NPATTERNS) {
        tag[0] = (char)('0' + (n + 1u) / 10u);
        tag[1] = (char)('0' + (n + 1u) % 10u);
        tag[2] = 0;
        str_cpy(name, PATTERNS[n].name, UL_PNAME_MAX);
#if FELUCCA_UNLEASHED
    } else if (n < NPATTERNS + N_UL_SEQ_PHRASES) {
        uint32_t pi = n - NPATTERNS;
        uint32_t num = pi + 1u;
        tag[0] = 'L';
        tag[1] = (char)('0' + (num / 10u) % 10u);
        tag[2] = (char)('0' + (num % 10u));
        tag[3] = 0;
        str_cpy(name, UL_SEQ_PHRASES[pi].name, UL_PNAME_MAX);
    } else if (n < NPATTERNS + N_UL_SEQ_PHRASES + up_pat_count()) {
        uint32_t k = up_pat_nth(n - NPATTERNS - N_UL_SEQ_PHRASES);
        up_slot_label(tag, k);
        up_name(k, name);
    } else {
        uint32_t u = n - NPATTERNS - N_UL_SEQ_PHRASES - up_pat_count();
        tag[0] = 'U';
        tag[1] = (char)('0' + (((u + 1u) / 10u) % 10u));
        tag[2] = (char)('0' + ((u + 1u) % 10u));
        tag[3] = 0;
        str_cpy(name, ul_usr_phr_label(u), UL_PNAME_MAX);
    }
#else
    } else {
        uint32_t k = up_pat_nth(n - NPATTERNS);
        up_slot_label(tag, k);
        up_name(k, name);
    }
#endif
}

static void pat_load(track_t *t, uint32_t n)
{
#if FELUCCA_UNLEASHED
    ul_phr_preview_stop();
#endif
    load_begin(t, UNDO_PAT);
    if (n < NPATTERNS)
        load_pat16(t, PATTERNS[n].note, PATTERNS[n].flags);
#if FELUCCA_UNLEASHED
    else if (n < NPATTERNS + N_UL_SEQ_PHRASES)
        load_ul_phrase(t, n - NPATTERNS);
    else if (n < NPATTERNS + N_UL_SEQ_PHRASES + up_pat_count())
        up_pat_load(t, up_pat_nth(n - NPATTERNS - N_UL_SEQ_PHRASES));
    else
        (void)ul_usr_phr_load_to_track(t, n - NPATTERNS - N_UL_SEQ_PHRASES - up_pat_count());
#else
    else
        up_pat_load(t, up_pat_nth(n - NPATTERNS));
#endif
    pat_sig[trk_index(t)] = steps_sig(t);
    pat_last[trk_index(t)] = (uint8_t)(n + 1u);
    pat_from[trk_index(t)] = 0;                     /* (a phrase: no PROJECT slot) */
    load_end(t);
    ui.force = 1;
}

/* a pattern load would throw away steps of the user's (recorded, edited, from a project): ask first */
static int pat_needs_confirm(const track_t *t)
{
    return !seq_is_empty(t) && steps_sig(t) != pat_sig[trk_index(t)];
}

static uint32_t pat_pick(void)                   /* ui.ppick inside the active (filtered) list */
{
#if FELUCCA_UNLEASHED
    uint32_t n = pat_filt_count();
    if (!n) return 0u;
    return ui.ppick < n ? ui.ppick : n - 1u;
#else
    uint32_t n = pat_count();
    return ui.ppick < n ? ui.ppick : n - 1u;
#endif
}

#if FELUCCA_UNLEASHED
static uint32_t pat_genre_of(uint32_t global_idx)
{
    if (global_idx < NPATTERNS)
        return 8u; /* CLASSIC */
    if (global_idx < NPATTERNS + N_UL_SEQ_PHRASES)
        return 1u + (uint32_t)(UL_SEQ_PHRASES[global_idx - NPATTERNS].genre % UL_PHRASE_GENRE_N);
    return 9u; /* USER */
}

static uint32_t pat_filt_count(void)
{
    uint32_t tot = pat_count(), i, cnt = 0u;
    if (ul_phr_genre == 0u)
        return tot;
    for (i = 0u; i < tot; i++)
        if (pat_genre_of(i) == ul_phr_genre)
            cnt++;
    return cnt;
}

static uint32_t pat_filt_idx(uint32_t filt_pos)
{
    uint32_t tot = pat_count(), i, seen = 0u, last = 0u;
    if (ul_phr_genre == 0u)
        return filt_pos < tot ? filt_pos : (tot ? tot - 1u : 0u);
    for (i = 0u; i < tot; i++) {
        if (pat_genre_of(i) == ul_phr_genre) {
            if (seen == filt_pos)
                return i;
            last = i;
            seen++;
        }
    }
    return last;
}

static uint32_t pat_pick_global(void)
{
    return pat_filt_idx(pat_pick());
}

static void ul_phr_preview_toggle(uint32_t ti, uint32_t pat_idx)
{
    if (ul_phr_prev.active && ul_phr_prev.pat_idx == (uint16_t)pat_idx)
        ul_phr_preview_stop();
    else
        ul_phr_preview_start(ti, pat_idx);
}
#endif

/* SAVE > PHRASES LOAD: pattern n into track t, "LOADED 03 MELODY" */
#if FELUCCA_UNLEASHED
static void ul_phr_preview_stop(void)
{
    uint32_t ti;
    uint8_t was_auto;
    if (!ul_phr_prev.active)
        return;
    ti = ul_phr_prev.trk % NTRK;
    was_auto = ul_phr_prev.auto_started;
    ul_phr_prev.active = 0u;
    ul_phr_prev.auto_started = 0u;
    seq_release(&trk[ti]);
    {
        uint32_t len = trk[ti].p[P_SLEN] > 0 ? (uint32_t)trk[ti].p[P_SLEN] : 1u;
        if (trk[ti].seq_idx >= len)
            trk[ti].seq_idx = (uint16_t)(trk[ti].seq_idx % len);
    }
    if (was_auto)
        transport_req = 2u;
    ui.force = 1;
}

static void ul_phr_preview_start(uint32_t ti, uint32_t pat_idx)
{
    track_t *t = &trk[ti % NTRK];
    uint32_t i, e, s, max_s = 128u;
    uint16_t len = 16u;
    uint8_t div = (uint8_t)t->p[P_SDIV];
    uint8_t swg = (uint8_t)t->p[P_SSWING];
    uint8_t gate = (uint8_t)t->p[P_SGATE];
    int was_active = (ul_phr_prev.active && ul_phr_prev.trk == (uint8_t)(ti % NTRK));
    uint8_t keep_auto = was_active ? ul_phr_prev.auto_started : 0u;

    for (i = 0u; i < max_s; i++)
        step_clear(&ul_phr_prev_steps[i]);

    if (pat_idx < NPATTERNS) {
        const uint8_t *note = PATTERNS[pat_idx].note;
        const uint8_t *flags = PATTERNS[pat_idx].flags;
        for (i = 0u; i < 16u; i++) {
            step_t *st = &ul_phr_prev_steps[i];
            uint8_t nn = note[i], fl = flags[i];
            st->note[0] = nn;
            st->n = nn ? 1u : 0u;
            st->time = (fl & 4u) ? ST_TIE : (nn ? ST_NOTE : ST_REST);
            st->flags = nn ? (uint8_t)(fl & (SF_ACCENT | SF_SLIDE | SF_RATCH)) : 0u;
            st->vel = nn ? 96u : 0u;
            if (drum_track(t))
                step_to_grid(st);
        }
        len = 16u;
    } else if (pat_idx < NPATTERNS + N_UL_SEQ_PHRASES) {
        const ul_seq_phrase_t *ph = &UL_SEQ_PHRASES[pat_idx - NPATTERNS];
        len = (uint16_t)clamp((int32_t)ph->len, 1, (int32_t)max_s);
        div = ph->div;
        swg = ph->swing;
        gate = ph->gate;
        for (e = 0u; e < ph->nev; e++) {
            const ul_seq_ev_t *ev = &ph->ev[e];
            if ((uint32_t)ev->step >= len) continue;
            step_t *st = &ul_phr_prev_steps[ev->step];
            uint32_t cnt = 0u, k;
            for (k = 0u; k < 4u; k++) {
                if (ev->n[k] > 0u && ev->n[k] <= 127u)
                    st->note[cnt++] = ev->n[k];
            }
            if (!cnt) continue;
            st->n = (uint8_t)cnt;
            st->time = ST_NOTE;
            st->vel = ev->vel ? ev->vel : 100u;
            st->flags = ev->flags;
            for (s = 1u; s < ev->dur && (ev->step + s) < len; s++) {
                step_t *ts = &ul_phr_prev_steps[ev->step + s];
                if (ts->time == ST_REST) {
                    ts->time = ST_TIE;
                    ts->n = st->n;
                    for (k = 0u; k < st->n; k++) ts->note[k] = st->note[k];
                }
            }
        }
        if (drum_track(t)) {
            for (i = 0u; i < len; i++)
                step_to_grid(&ul_phr_prev_steps[i]);
        }
    } else if (pat_idx < NPATTERNS + N_UL_SEQ_PHRASES + up_pat_count()) {
        uint32_t k = up_pat_nth(pat_idx - NPATTERNS - N_UL_SEQ_PHRASES);
        up_pat_fill(t, k, ul_phr_prev_steps, &len, &div, &swg, &gate);
    } else {
        uint32_t u = pat_idx - NPATTERNS - N_UL_SEQ_PHRASES - up_pat_count();
        (void)ul_usr_phr_fill_preview(u, ul_phr_prev_steps, &len, &div, &swg, &gate);
    }

    ul_phr_prev.trk = (uint8_t)(ti % NTRK);
    ul_phr_prev.pat_idx = (uint16_t)pat_idx;
    ul_phr_prev.len = len;
    ul_phr_prev.div = div;
    ul_phr_prev.swing = swg;
    ul_phr_prev.gate = gate;
    ul_phr_prev.active = 1u;

    seq_release(t);
    t->seq_idx = (uint16_t)(len - 1u);
    t->seq_pos = 0x7FFFFFFFu;

    if (!song.playing && !chain_busy()) {
        ul_phr_prev.auto_started = keep_auto ? keep_auto : 1u;
        song.paused = 0u;
        transport_req = 1u;
    } else {
        ul_phr_prev.auto_started = keep_auto;
    }
    ui.force = 1;
}
#endif

static void pat_load_ui(track_t *t, uint32_t n)
{
    char tag[4], nm[UL_PNAME_MAX], b[40];
    pat_label(n, tag, nm);
    pat_load(t, n);
    str_cpy(b, tag, sizeof b);
    str_cpy(b + str_len(b), " ", 2);
    str_cpy(b + str_len(b), nm, sizeof b - str_len(b));
    ui_say("LOADED ", b);
}

/* the track's settings, not the sound's: what a sound load (factory or user preset, an engine jump,
 * TOOLS INIT) leaves alone. The mix (LEVEL, PAN, MUTE: the TRACKS faders), the arpeggiator (ARP, ARP 2),
 * the scale and key map (SCL), the pattern parameters (LEN, DIV, SWING, GATE; 1.2: QUANTIZE) and the SLICER
 * insert, which chops whatever the track plays in time with its sequencer */
static int param_kept(uint32_t i)
{
    return i == P_LEVEL || i == P_PAN || i == P_MUTE || (i >= P_AMODE && i <= P_SGATE) ||
           (i >= P_SLCR && i <= P_SLDEPTH) || i == P_CHRD || i == P_VOIC || i == P_SQNT;
}

/* a retired preset kept as an alias, so stored preset numbers stay valid: SAMPLE 1, once TRANH, is PIANO
 * (tools/gen_samples.py SMP_SET_ORIG). It loads as the original; browsing skips it. -> the preset k stands for.
 * (SAMPLE 4, once PERC, is past SMP_NPRESETS: apply_preset_to loads it as DRUM) */
static int eng_is_smp_presets(const engine_t *e)
{
#if FELUCCA_UNLEASHED
    return e->presets == SMP_PRESET_TABLE || e->presets == SMP_PRO_PRESETS;
#else
    return e->presets == SMP_PRESET_TABLE;
#endif
}
static uint32_t preset_orig(const engine_t *e, uint32_t k)
{
    return eng_is_smp_presets(e) && k < SMP_NSETS ? SMP_SET_ORIG[k] : k;
}

/* the presets of engine e that browsing shows before preset k (k = npresets: all of them) */
static uint32_t preset_rank(const engine_t *e, uint32_t k)
{
    uint32_t i, n = 0;
    if (!eng_is_smp_presets(e))
        return k;
    for (i = 0; i < k; i++)
        n += preset_orig(e, i) == i;
    return n;
}

#define preset_shown(e) (ENGINES[e]->npresets - (eng_is_smp_presets(ENGINES[e]) ? SMP_NALIAS : 0u))

#if !FELUCCA_FM4
/* DIGITAL (engine 1, retired): t's sound = p, values as DIGITAL has them, converted to FM6 with a patch of its own
 * (fm4_convert.c). Every path that brings a DIGITAL sound into a track ends here: a track never keeps engine 1 */
static void fm4_apply(track_t *t, int16_t *p)
{
    uint8_t v[FP_SIZE + 1u];
    uint32_t pr = fm4_convert(p, v), tr = trk_index(t), f;
    fm6_set_patch(tr, v);
    f = motion_guard();                               /* the audio ISR sees the old sound or the new one */
    memcpy(t->p, p, sizeof t->p);
    t->eng_req = ENGI_FM6;
    t->preset = (uint8_t)pr;
    motion_unguard(f);
    fm6_adopt(tr);                                    /* SLOT OWN: the converted patch is the track's own */
}
static void fm4_track(track_t *t)                     /* t holds a DIGITAL sound (engine 1): convert it */
{
    int16_t p[P_COUNT];
    memcpy(p, t->p, sizeof p);
    fm4_apply(t, p);
}
#if FELUCCA_UNLEASHED
static void ul_apply_preset_fx_mode(uint32_t eng, int16_t *p);
#endif
/* DIGITAL preset k (a stored preset number of engine 1: the editor's PRESET, SET G_ENGSEL, an old project's
 * power-on sound): its sound as a preset load sets it, converted. The sound only (not the steps, not param_kept) */
static void fm4_load_preset(track_t *t, uint32_t k)
{
    int16_t p[P_COUNT];
    uint32_t i;
    load_begin(t, UNDO_SOUND);
    panic_req |= (uint8_t)(1u << trk_index(t));
    t->mw = 0u;
    t->at = 0u;
#if FELUCCA_UNLEASHED
    memset(ul_v_poly_at[trk_index(t)], 0, sizeof(ul_v_poly_at[0]));
    if (t->eng_req % NENGINES == ENGI_DRONE) {
        uint32_t ti_d = trk_index(t) % NPART;
        drone_st[ti_d].latched = 0u;
    }
#endif
    t->user = 0;
    if (t == TSEL)
        sync_reload = 1;
    memcpy(p, t->p, sizeof p);
    for (i = 0; i < P_E0; i++)
        if (!param_kept(i))
            p[i] = TP[i].def;
    fm4_preset_values(p, k);
    fm4_apply(t, p);
#if FELUCCA_UNLEASHED
    ul_apply_preset_fx_mode(ENGI_FM6, t->p);
    ul_preset_base_capture(t);
#endif
    load_end(t);
}
#endif

static void set_engine_of(track_t *t, uint32_t ei);
/* preset pi of the engine the track asked for: the sound only (not the steps, not param_kept) */
#if FELUCCA_UNLEASHED
static int preset_is_init_entry(uint32_t e, uint32_t k);
static int ul_name_is_init(const char *nm)
{
    uint32_t len;
    if (!nm || !nm[0])
        return 0;
    if (str_eq(nm, "INIT"))
        return 1;
    if (nm[0] == 'I' && nm[1] == 'N' && nm[2] == 'I' && nm[3] == 'T' && nm[4] == ' ')
        return 1;
    len = str_len(nm);
    return len >= 5u && nm[len - 5u] == ' ' && nm[len - 4u] == 'I' && nm[len - 3u] == 'N' &&
           nm[len - 2u] == 'I' && nm[len - 1u] == 'T';
}
static uint32_t first_showcase_preset(uint32_t ei)
{
    uint32_t e_idx = ei % NENGINES, p;
    const engine_t *e = ENGINES[e_idx];
    if (!e || !e->npresets)
        return 0u;
    for (p = 0u; p < e->npresets; p++) {
        if (preset_orig(e, p) != p)
            continue;
        if (preset_is_init_entry(e_idx, p))
            continue;
        if (ul_name_is_init(e->presets[p].name))
            continue;
        return p;
    }
    return 0u;
}
#include "unleashed/lote10/ul_showcase.c"

static void ul_apply_preset_fx_mode(uint32_t eng, int16_t *p)
{
    uint32_t e = eng % NENGINES;
    uint32_t mode = ul_preset_fx_mode;
    if (mode == 1u)
        return;
    if (mode >= 2u) {
        p[P_DLY] = 0;
        p[P_REV] = 0;
        return;
    }
    switch (e) {
    case 3u:            /* LOFI */
    case ENGI_DRUM:     /* 10 DRUM */
    case ENGI_SID:      /* 23 SID */
    case ENGI_DRUMX:    /* 34 DRUM-X */
    case ENGI_HEX:      /* 40 HEX */
    case ENGI_BSMONO:   /* 59 BS-MONO */
        p[P_DLY] = 0;
        if (p[P_REV] > 6) p[P_REV] = 6;
        break;
    case 0u:            /* ANALOG */
    case ENGI_WHEEL:    /* 7 TONEWHEEL */
    case ENGI_CS80:     /* 18 CS-POLY */
    case ENGI_PROPHET:  /* 24 PROPHET */
    case ENGI_JUNO:     /* 26 J-106 */
    case ENGI_P5:       /* 32 P5 */
    case ENGI_RODEO:    /* 44 RODEO */
    case ENGI_P600:     /* 48 POLY-600 */
    case ENGI_FRODHES:  /* 58 FRODHES */
    case ENGI_TZFM_LPG: /* 71 TZFM-LPG */
    case ENGI_BRASS_LIP:/* 74 BRASS-LIP */
        if (p[P_DLY] > 6) p[P_DLY] = 6;
        if (p[P_REV] > 14) p[P_REV] = 14;
        break;
    case ENGI_FM6:      /* 12 FM6 — relaxed to match SURGE loudness/space */
    case ENGI_CZ:       /* 27 CZ */
    case ENGI_MARE:     /* 45 MARE */
        if (p[P_DLY] > 28) p[P_DLY] = 28;
        if (p[P_REV] > 38) p[P_REV] = 38;
        break;
    default:
        break;
    }
}
#endif
static void preset_params(uint32_t eng, uint32_t pi, int16_t *p)
{
    const engine_t *e = ENGINES[eng % NENGINES];
    uint32_t i;
    for (i = 0; i < P_E0; i++)
        if (!param_kept(i))
            p[i] = TP[i].def;
    for (i = 0; i < 8u; i++)
        p[P_E0 + i] = (eng % NENGINES == ENGI_FM6 && i == 7u)
                    ? (int16_t)(uint8_t)e->presets[pi].e[7]
                    : (int16_t)e->presets[pi].e[i];
    p[P_ATK] = e->presets[pi].env[0];
    p[P_DEC] = e->presets[pi].env[1];
    p[P_SUS] = e->presets[pi].env[2];
    p[P_REL] = e->presets[pi].env[3];
    p[P_ED_FLT] = e->presets[pi].fenv;
    p[P_VOICE] = e->presets[pi].mono ? V_LEGATO : V_POLY;
    {
        static const uint8_t FX_DEF[4] = {0, 24, 28, 36};
        const preset_t *pr = &e->presets[pi];
        for (i = 0; i < 4u; i++)
            p[P_DIST + i] = (int16_t)(pr->fx[i] ? pr->fx[i] - 1 : FX_DEF[i]);
    }
#if FELUCCA_UNLEASHED
    if (eng % NENGINES == ENGI_P600) {
        p600_preset(p, pi);
        p[P_M3SRC] = MS_VEL;
        p[P_M3DST] = MD_CUT;
        p[P_M4SRC] = MS_MODW;
        p[P_M4DST] = MD_DEPTH;
    }
    ul_apply_preset_fx_mode(eng, p);
    /* Ensure every preset named "*MORPH*" actually morphs live on first keypress (LFO + MW -> Shape/Filter) */
    {
        const char *nm = e->presets[pi].name;
        if (nm) {
            const char *q = nm;
            int has_morph = 0;
            while (q[0] && q[1] && q[2] && q[3] && q[4]) {
                if ((q[0] == 'M' || q[0] == 'm') && (q[1] == 'O' || q[1] == 'o') &&
                    (q[2] == 'R' || q[2] == 'r') && (q[3] == 'P' || q[3] == 'p') &&
                    (q[4] == 'H' || q[4] == 'h')) {
                    has_morph = 1;
                    break;
                }
                q++;
            }
            if (has_morph) {
                if (p[P_LD_SHP] == 0 && p[P_LD_FLT] == 0) {
                    p[P_LRATE] = (p[P_LRATE] < 18) ? 28 : p[P_LRATE];
                    p[P_LD_SHP] = 44;
                    p[P_LD_FLT] = 28;
                }
                if (p[P_M4SRC] == 0 || p[P_M4DST] == 0) {
                    p[P_M4SRC] = MS_MODW;
                    p[P_M4DST] = MD_SHP;
                    p[P_M4AMT] = 64;
                }
            }
        }
    }
#endif
}

static void apply_preset_to(track_t *t, uint32_t pi)
{
    const engine_t *e = ENGINES[t->eng_req % NENGINES];
#if !FELUCCA_FM4
    if (t->eng_req % NENGINES == ENGI_DIGITAL) {
        fm4_load_preset(t, pi);
        return;
    }
#endif
    if (t->eng_req % NENGINES == ENGI_SAMPLE && pi == SMP_SET_PERC) {   /* SAMPLE preset 4 was PERC (retired, a stored */
        set_engine_of(t, ENGI_DRUM);                  /* number: the editor's PRESET, a favourite): DRUM's kit */
        return;                                       /* (core.h drum_from_perc) */
    }
#if FELUCCA_UNLEASHED
    if (t->preset != pi) {
        int sss_live = 0;
        for (uint32_t vi = 0u; vi < NVOICE; vi++) {
            if (t->v[vi].active) { sss_live = 1; break; }
        }
        if (sss_live) ul_sss_capture_switch(trk_index(t));
    }
#endif
    load_begin(t, UNDO_SOUND);
    panic_req |= (uint8_t)(1u << trk_index(t));       /* MONO/POLY may change: release what sounds */
    t->mw = 0u;
    t->at = 0u;
#if FELUCCA_UNLEASHED
    memset(ul_v_poly_at[trk_index(t)], 0, sizeof(ul_v_poly_at[0]));
    if (t->eng_req % NENGINES == ENGI_DRONE) {
        uint32_t ti_d = trk_index(t) % NPART;
        drone_st[ti_d].latched = 0u;
    }
#ifdef UNLEASHED_UL_MODX_STATE_H
    if (t->eng_req % NENGINES == ENGI_MODULARX) {
        ul_modx_apply_preset(trk_index(t), pi);
    }
#endif
#endif
    t->user = 0;
#if FELUCCA_UNLEASHED
    trk_init_flag[trk_index(t)] = 0u;
    trk_ext_lib[trk_index(t)] = 0u;
#endif
    if (t == TSEL)
        sync_reload = 1;
    if (!e->npresets) {
        load_end(t);
        return;
    }
    pi = preset_orig(e, pi % e->npresets);
    t->preset = (uint8_t)pi;
    preset_params(t->eng_req, pi, t->p);
    fm6_track_loaded(t);                              /* FM6: the preset's patch (its SLOT) */
#if FELUCCA_UNLEASHED
    if (t->eng_req % NENGINES == ENGI_P5)
        p5s_load_preset(trk_index(t), pi);
#ifdef UNLEASHED_UL_VOXPRO_STATE_H
    if (t->eng_req % NENGINES == ENGI_VOXPRO)
        vxp2_apply_preset(trk_index(t), pi);
#endif
#ifdef UNLEASHED_UL_HYPER8_STATE_H
    if (t->eng_req % NENGINES == ENGI_HYPER8)
        h8_load_preset(trk_index(t), pi);
#endif
#ifdef UNLEASHED_UL_FAUNA2_STATE_H
    if (t->eng_req % NENGINES == ENGI_FAUNA)
        fna2_apply_preset(trk_index(t), pi);
#endif
#ifdef UNLEASHED_VAPRO_DSP_DONE
    if (t->eng_req % NENGINES == ENGI_VAPRO)
        vapro_apply_preset(trk_index(t), pi);
#endif
#ifdef UNLEASHED_ENG_SEEDS_C
    if (t->eng_req % NENGINES == ENGI_SEEDS)
        seeds_apply_preset(trk_index(t), pi);
#endif
#ifdef UNLEASHED_ENG_VITALIS_C
    if (t->eng_req % NENGINES == ENGI_VITALIS)
        vtl_apply_preset(trk_index(t), pi);
#endif
#ifdef UNLEASHED_UL_SING_STATE_H
    if (t->eng_req % NENGINES == ENGI_VOXSING)
        ul_sing_apply_preset(trk_index(t), pi);
#endif
#ifdef UNLEASHED_ENG_MORPHO_RD_C
    if (t->eng_req % NENGINES == ENGI_MORPHO_RD)
        mrd_apply_preset(trk_index(t), pi);
#endif
#ifdef UNLEASHED_ENG_WGUIDE_C
    if (t->eng_req % NENGINES == ENGI_PHYS2)
        wg_apply_preset(trk_index(t), pi);
#endif
#ifdef UNLEASHED_ENG_ADDITIVE64_C
    if (t->eng_req % NENGINES == ENGI_ADDITIVE64)
        add64_apply_preset(trk_index(t), pi);
#endif
#ifdef UNLEASHED_UL_WHEEL_B3_C
    if (t->eng_req % NENGINES == ENGI_WHEEL)
        ul_wheel_b3_reset(trk_index(t));
#endif
#ifdef UNLEASHED_ENG_SUBHARM_C
    if (t->eng_req % NENGINES == ENGI_SUBHARM)
        ul_subharm_reset(trk_index(t));
#endif
#ifdef ENGI_BSMONO
    if (t->eng_req % NENGINES == ENGI_BSMONO)
        bs2_apply_preset(trk_index(t), pi);
#endif
    ul_showcase_apply(t, trk_index(t), t->eng_req % NENGINES, pi);
    ul_apply_preset_fx_mode(t->eng_req, t->p);
    ul_preset_base_capture(t);
#endif
    load_end(t);
}

/* the engine's defaults and its first preset. With the audio IRQ off: the ISR sees the old engine with
 * its values or the new one with its own (voice.c engine_block), never one with the other's */
static void set_engine_of(track_t *t, uint32_t ei)
{
    const engine_t *e;
    uint32_t i;
    ei = ul_engine_resolve_alias((uint8_t)(ei % NENGINES));
    e = ENGINES[ei % NENGINES];
#if !FELUCCA_FM4
    if (ei % NENGINES == ENGI_DIGITAL) {             /* DIGITAL (retired): its first preset, as FM6 */
        fm4_load_preset(t, 0);
        return;
    }
#endif
    load_begin(t, UNDO_SOUND);
    fm1_irq_off();
    t->eng_req = (uint8_t)(ei % NENGINES);
    t->mw = 0u;
    t->at = 0u;
#if FELUCCA_UNLEASHED
    memset(ul_v_poly_at[trk_index(t)], 0, sizeof(ul_v_poly_at[0]));
#endif
    for (i = 0; i < 8u; i++)
        t->p[P_E0 + i] = e->edit[i].def;
#if FELUCCA_UNLEASHED
    apply_preset_to(t, first_showcase_preset(ei));
    ul_preset_base_capture(t);
    if (t == TSEL && !ul_keep_browser_filter)
        ul_browser_reset_filters();
#else
    apply_preset_to(t, 0);
#endif
    fm1_irq_on();
    load_end(t);
}

static void apply_preset(uint32_t pi) { apply_preset_to(TSEL, pi); }
static void set_engine(uint32_t ei) { set_engine_of(TSEL, ei); }

/* CLEAN INIT (1.5.5, #190): the engine's basic sound, nothing added: E1..E8 at the engine's own defaults (not its first
 * preset's), every other sound value at its default (TP: no FX sends DIST CHO DLY REV, INSERT OFF, no LFO or ENV DEST
 * amounts, the MOD slots off, no GLIDE, POLY), the ENV neutral (ATK 0, SUS 100 %, a short REL; DRUM: its kit's own, so
 * the hits ring as they should); FM6 the init voice (one sine carrier, ALGORITHM 1; SLOT OWN). What INIT keeps stays
 * (param_kept: LEVEL PAN MUTE, ARP, SCL, the sequence, SLICER, the chord keys); the steps stay. One undo, as INIT
 * (SAVE held). INIT itself is unchanged (the engine's defaults and its first preset) */
#define CLEAN_REL 40                                   /* ~18 ms */
static void clean_engine_of(track_t *t)
{
    uint32_t ei = t->eng_req % NENGINES, i;
    const engine_t *e = ENGINES[ei];
#if !FELUCCA_FM4
    if (ei == ENGI_DIGITAL) {                         /* (retired: it becomes FM6, fm4_track) */
        set_engine_of(t, ei);
        return;
    }
#endif
    load_begin(t, UNDO_SOUND);
    set_engine_of(t, ei);                             /* (nested in this load: one undo copy, from before) */
#if FELUCCA_UNLEASHED
    ul_showcase_clear(trk_index(t));
    ul_ext.duell[trk_index(t)].trim_off = 0;
#endif
    fm1_irq_off();
    for (i = 0; i < P_E0; i++)
        if (!param_kept(i))
            t->p[i] = TP[i].def;
    for (i = 0; i < 8u; i++)
        t->p[P_E0 + i] = e->edit[i].def;
    if (ei == ENGI_DRUM && e->npresets) {
        t->p[P_ATK] = e->presets[0].env[0];
        t->p[P_DEC] = e->presets[0].env[1];
        t->p[P_SUS] = e->presets[0].env[2];
        t->p[P_REL] = e->presets[0].env[3];
    } else {
        t->p[P_ATK] = 0;
        t->p[P_SUS] = TP[P_SUS].max;
        t->p[P_REL] = CLEAN_REL;
    }
    fm1_irq_on();
    if (ei == ENGI_FM6) {                             /* the init voice as the track's own patch (SLOT: OWN) */
        uint8_t v[FP_SIZE + 1u];
        fm6_unpack(FM6_INIT, v);
        fm6_set_patch(trk_index(t), v);
        fm6_adopt(trk_index(t));
    }
#if FELUCCA_UNLEASHED
    if (ei == ENGI_P5)
        p5s_load_preset(trk_index(t), 0);
    if (ei == ENGI_P600) {
        p600_preset(t->p, 255u);
        t->p[P_M3SRC] = MS_VEL;
        t->p[P_M3DST] = MD_CUT;
        t->p[P_M4SRC] = MS_MODW;
        t->p[P_M4DST] = MD_DEPTH;
        t->p[P_M4AMT] = 63;
    }
    memset(&ul_ext.duell[trk_index(t)], 0, sizeof ul_ext.duell[0]);
#ifdef UNLEASHED_VAPRO_DSP_DONE
    if (ei == ENGI_VAPRO) {
        memset(&ul_vapro_cfg[trk_index(t)], 0, sizeof ul_vapro_cfg[0]);
        vp_rt[trk_index(t)].synced = 0u;
        ul_vapro_ensure_defaults();
        ul_vapro_dirty = 1u;
    }
#endif
    if (duell_mph_trk == trk_index(t) + 1u)
        duell_mph_trk = 0;
#endif
    load_end(t);
}
static void clean_engine(void) { clean_engine_of(TSEL); }
#if FELUCCA_UNLEASHED
#include "unleashed/stallion/init_presets.c"

static void ul_reset_page_fields(track_t *t, uint32_t pg_idx, const ul_preset_base_t *b)
{
    uint32_t ti = trk_index(t) % NTRK, slot;
    if (pg_idx == 0xFFu) {
        if (home_levels()) {
            int16_t cur_lvl = t->p[P_LEVEL];
            int16_t cand = (b && b->valid) ? b->p[P_LEVEL] : TP[P_LEVEL].def;
            t->p[P_LEVEL] = cand >= 80 ? cand : (cur_lvl >= 80 ? cur_lvl : 100);
            t->p[P_MUTE] = 0;
        } else {
            for (slot = 0u; slot < 8u; slot++) {
                track_t *ht = t;
                int is_lvl = 0;
                uint32_t id = ul_home_slot_param(slot, &ht, &is_lvl);
                if (!ht || id >= P_COUNT)
                    continue;
                if (id == P_LEVEL) {
                    int16_t cur_lvl = ht->p[P_LEVEL];
                    int16_t cand = (ht == t && b && b->valid) ? b->p[P_LEVEL] : TP[P_LEVEL].def;
                    ht->p[P_LEVEL] = cand >= 80 ? cand : (cur_lvl >= 80 ? cur_lvl : 100);
                } else if (id == P_MUTE) {
                    ht->p[P_MUTE] = 0;
                } else {
                    const ul_preset_base_t *hb = &ul_preset_base[trk_index(ht) % NTRK];
                    ht->p[id] = (hb && hb->valid) ? hb->p[id] : track_desc(ht, id)->def;
                }
            }
        }
        return;
    }
    if (pg_idx >= NPAGES)
        return;
    {
        const page_t *pg = &PAGES[pg_idx];
        for (slot = 0u; slot < 4u; slot++) {
            uint32_t id = pg->id[slot];
            if (id == 0xFFu)
                continue;
            if (pg->scope == SC_GLOBAL) {
                if ((id >= G_DTIME && id <= G_CDEPTH) || id == G_RTYPE || id == G_DRLVL || id == G_DRREV) {
                    if (id >= G_CRATE && id <= G_DRREV && b && b->valid)
                        song.g[id] = b->g_fx[id - G_CRATE];
                    else
                        song.g[id] = GP[id].def;
                }
            } else if (pg->scope == SC_TRACK || pg->scope == SC_ENGINE) {
                uint32_t pid = (pg->graph == GR_MOD) ? (id + 3u * mod_ui_slot) : id;
                if (pid < P_COUNT) {
                    if (pid == P_LEVEL) {
                        int16_t cur_lvl = t->p[P_LEVEL];
                        int16_t cand = (b && b->valid) ? b->p[P_LEVEL] : TP[P_LEVEL].def;
                        t->p[P_LEVEL] = cand >= 80 ? cand : (cur_lvl >= 80 ? cur_lvl : 100);
                    } else if (pid == P_MUTE) {
                        t->p[P_MUTE] = 0;
                    } else {
                        t->p[pid] = (b && b->valid) ? b->p[pid] : track_desc(t, pid)->def;
                    }
                }
            }
        }
        if (pg->scope == SC_TRK) {
            static const uint8_t MIX_ID[4] = {P_LEVEL, P_PAN, P_REV, P_MUTE};
            for (slot = 0u; slot < 4u; slot++) {
                uint32_t pid = MIX_ID[slot];
                if (pid == P_LEVEL) {
                    int16_t cur_lvl = t->p[P_LEVEL];
                    int16_t cand = (b && b->valid) ? b->p[P_LEVEL] : TP[P_LEVEL].def;
                    t->p[P_LEVEL] = cand >= 80 ? cand : (cur_lvl >= 80 ? cur_lvl : 100);
                } else if (pid == P_MUTE) {
                    t->p[P_MUTE] = 0;
                } else {
                    t->p[pid] = (b && b->valid) ? b->p[pid] : TP[pid].def;
                }
            }
        }
        switch (pg->graph) {
        case GR_INS:
            crv_filt[ti] = (b && b->valid) ? b->crv_filt : 0;
            ins_ul_reset(0u, ti);
            break;
        case GR_INS2:
        case GR_INS2M:
            if (b && b->valid) ul_ext.ins2[ti] = b->ins2;
            else memset(&ul_ext.ins2[ti], 0, sizeof ul_ext.ins2[ti]);
            ins_ul_reset(1u, ti);
            break;
        case GR_INS3:
        case GR_INS3M:
            if (b && b->valid) ul_ins3[ti] = b->ins3;
            else memset(&ul_ins3[ti], 0, sizeof ul_ins3[ti]);
            ins_ul_reset(2u, ti);
            break;
        case GR_VOCOD:
            if (b && b->valid) ul_voc_cfg[ti] = b->voc;
            else memset(&ul_voc_cfg[ti], 0, sizeof ul_voc_cfg[ti]);
            break;
        case GR_DUAL_A:
        case GR_DUAL_B:
            if (b && b->valid) ul_dual_cfg[ti] = b->dual;
            else memset(&ul_dual_cfg[ti], 0, sizeof ul_dual_cfg[ti]);
            break;
        case GR_SMAT:
            if (b && b->valid) memcpy(ul_smat[ti], b->smat, sizeof ul_smat[ti]);
            else memset(ul_smat[ti], 0, sizeof ul_smat[ti]);
            ul_smat_refresh_flags(ti);
            break;
        case GR_SHAPER:
            if (b && b->valid) ul_ar_cfg[ti] = b->ar;
            else memset(&ul_ar_cfg[ti], 0, sizeof ul_ar_cfg[ti]);
            break;
        case GR_MSEG:
            if (b && b->valid) ul_mseg_cfg[ti] = b->mseg;
            else memset(&ul_mseg_cfg[ti], 0, sizeof ul_mseg_cfg[ti]);
            break;
        case GR_XYZ:
        case GR_XYZ_MAP:
            if (b && b->valid) ul_xyz_cfg[ti] = b->xyz;
            else memset(&ul_xyz_cfg[ti], 0, sizeof ul_xyz_cfg[ti]);
            break;
        case GR_LFO2A:
        case GR_LFO2B:
            if (b && b->valid) {
                lfo2_cfg[ti] = b->lfo2;
            } else {
                memset(&lfo2_cfg[ti], 0, sizeof lfo2_cfg[ti]);
                lfo2_cfg[ti].p[L2_RATE] = 48u;
            }
            break;
        case GR_SUB:
            ul_ext.duell[ti].sub_lvl = (b && b->valid) ? b->duell.sub_lvl : 0u;
            ul_ext.duell[ti].sub_wave = (b && b->valid) ? b->duell.sub_wave : 0u;
            ul_ext.duell[ti].sub_oct = (b && b->valid) ? b->duell.sub_oct : 0u;
            ul_ext.duell[ti].sub_harm = (b && b->valid) ? b->duell.sub_harm : 0u;
            break;
        case GR_TWIN1:
            ul_ext.duell[ti].f2_type = (b && b->valid) ? b->duell.f2_type : 0u;
            ul_ext.duell[ti].f2_cut_off = (b && b->valid) ? b->duell.f2_cut_off : 0;
            ul_ext.duell[ti].f2_res = (b && b->valid) ? b->duell.f2_res : 0u;
            ul_ext.duell[ti].f2_drv = (b && b->valid) ? b->duell.f2_drv : 0u;
            break;
        case GR_TWIN2:
            ul_ext.duell[ti].f2_route = (b && b->valid) ? b->duell.f2_route : 0u;
            ul_ext.duell[ti].f2_blend = (b && b->valid) ? b->duell.f2_blend : 0;
            ul_ext.duell[ti].f2_env = (b && b->valid) ? b->duell.f2_env : 0;
            ul_ext.duell[ti].f2_ktrk = (b && b->valid) ? b->duell.f2_ktrk : 0u;
            ul_ext.duell[ti].f2_link = (b && b->valid) ? b->duell.f2_link : 0u;
            break;
        case GR_CYC1:
            ul_ext.duell[ti].cyc_mode = (b && b->valid) ? b->duell.cyc_mode : 0u;
            ul_ext.duell[ti].cyc_rise_off = (b && b->valid) ? b->duell.cyc_rise_off : 0;
            ul_ext.duell[ti].cyc_fall_off = (b && b->valid) ? b->duell.cyc_fall_off : 0;
            ul_ext.duell[ti].cyc_curve = (b && b->valid) ? b->duell.cyc_curve : 0;
            break;
        case GR_CYC2:
            ul_ext.duell[ti].cyc_sync = (b && b->valid) ? b->duell.cyc_sync : 0u;
            break;
        case GR_VOICE4:
            ul_ext.duell[ti].drift = (b && b->valid) ? b->duell.drift : 0u;
            ul_ext.duell[ti].trim_off = (b && b->valid) ? b->duell.trim_off : 0;
            break;
        case GR_FUMI_ART:
            if (b && b->valid) ul_ext.fumi[ti] = b->fumi;
            else memset(&ul_ext.fumi[ti], 0, sizeof ul_ext.fumi[ti]);
            break;
        case GR_SK_ENV2:
            ul_ext.sk[ti].eg2_atk = (b && b->valid) ? b->sk.eg2_atk : 0u;
            ul_ext.sk[ti].eg2_dec = (b && b->valid) ? b->sk.eg2_dec : 0u;
            ul_ext.sk[ti].eg2_sus = (b && b->valid) ? b->sk.eg2_sus : 0u;
            ul_ext.sk[ti].eg2_rel = (b && b->valid) ? b->sk.eg2_rel : 0u;
            break;
#ifdef UNLEASHED_VAPRO_DSP_DONE
        case GR_VAPRO_PRO:
            if (b && b->valid) ul_vapro_cfg[ti] = b->vapro;
            else {
                memset(&ul_vapro_cfg[ti], 0, sizeof ul_vapro_cfg[ti]);
                vp_rt[ti].synced = 0u;
                ul_vapro_ensure_defaults();
            }
            ul_vapro_dirty = 1u;
            break;
#endif
#ifdef UNLEASHED_UL_HYPER8_STATE_H
        case GR_H8_TMPL:
            if (b && b->valid) ul_h8_cfg[ti] = b->h8;
            else memset(&ul_h8_cfg[ti], 0, sizeof ul_h8_cfg[ti]);
            h8_eff[ti].ok = 0u;
            break;
#endif
#ifdef UNLEASHED_UL_FAUNA2_STATE_H
        case GR_FAUNA_PRO:
            if (b && b->valid) ul_fna2_cfg[ti] = b->fna2;
            else fna2_reset_defaults(ti);
            break;
#endif
        default:
            break;
        }
    }
}

static uint32_t ul_reset_apply(uint32_t ti, uint32_t mode)
{
    track_t *t = &trk[ti % NTRK];
    const ul_preset_base_t *b = &ul_preset_base[ti % NTRK];
    uint8_t old_eng;
    int16_t old_voice, prev_level;
    uint32_t i, eff_mode = mode;
    ti %= NTRK;
    if (mode == 3u)
        return b->valid ? 0u : 1u;
    if (mode > 3u)
        return 1u;
    if (eff_mode == 0u && ul_mut_has_active_mutation(ti)) {
        if (b->valid) {
            eff_mode = 2u;
        } else {
            ul_mut_revert_orig(ti);
            return 0u;
        }
    }
    if (eff_mode == 2u && !b->valid)
        return 1u;
    old_eng = t->eng_req;
    old_voice = t->p[P_VOICE];
    prev_level = t->p[P_LEVEL];
    ul_base_skip = 1u;
    load_begin(t, UNDO_SOUND);
    fm1_irq_off();
    if (eff_mode == 0u) {
        ul_reset_page_fields(t, ui.home ? 0xFFu : ui.page, b);
    } else if (eff_mode == 1u) {
        uint32_t fam = ui.home ? (uint32_t)FAM_TRK : (uint32_t)cur_page()->fam;
        for (i = 0u; i < NPAGES; i++)
            if (PAGES[i].fam == fam && page_visible(i))
                ul_reset_page_fields(t, i, b);
        if (ui.home)
            ul_reset_page_fields(t, 0xFFu, b);
    } else {
        t->eng_req = b->eng_req;
        t->preset = b->preset;
        t->user = b->user;
        trk_init_flag[ti] = b->trk_init;
        trk_ext_lib[ti] = b->ext_lib;
        for (i = 0u; i < P_COUNT; i++)
            if (!param_kept(i))
                t->p[i] = b->p[i];
        ul_ext.duell[ti] = b->duell;
        ul_ext.ins2[ti] = b->ins2;
        ul_ext.p6[ti] = b->p6;
        ul_ext.fumi[ti] = b->fumi;
        ul_ext.sk[ti] = b->sk;
        crv_filt[ti] = b->crv_filt;
        lfo2_cfg[ti] = b->lfo2;
        ul_dual_cfg[ti] = b->dual;
        ul_ins3[ti] = b->ins3;
        ul_voc_cfg[ti] = b->voc;
        memcpy(ul_smat[ti], b->smat, sizeof ul_smat[ti]);
        ul_smat_refresh_flags(ti);
        ul_ar_cfg[ti] = b->ar;
        ul_mseg_cfg[ti] = b->mseg;
        ul_xyz_cfg[ti] = b->xyz;
        ins_ul_reset(0u, ti);
        ins_ul_reset(1u, ti);
        ins_ul_reset(2u, ti);
#ifdef UNLEASHED_UL_VOXPRO_STATE_H
        ul_vxp2_cfg[ti] = b->vxp2;
#endif
#ifdef UNLEASHED_UL_HYPER8_STATE_H
        ul_h8_cfg[ti] = b->h8;
        h8_eff[ti].ok = 0u;
#endif
#ifdef UNLEASHED_VAPRO_DSP_DONE
        ul_vapro_cfg[ti] = b->vapro;
        ul_vapro_dirty = 1u;
#endif
#ifdef UNLEASHED_UL_SURGE2_STATE_H
        ul_sx2_cfg[ti] = b->sx2;
        ul_sx2_active[ti] = b->sx2_active;
#endif
        song.g[G_CRATE] = b->g_fx[0];
        song.g[G_CDEPTH] = b->g_fx[G_CDEPTH - G_CRATE];
        song.g[G_RTYPE] = b->g_fx[G_RTYPE - G_CRATE];
        song.g[G_DRLVL] = b->g_fx[G_DRLVL - G_CRATE];
        song.g[G_DRREV] = b->g_fx[G_DRREV - G_CRATE];
#ifdef UNLEASHED_UL_WHEEL_B3_C
        ul_wheel_b3_reset(ti);
#endif
#ifdef UNLEASHED_ENG_SUBHARM_C
        ul_subharm_reset(ti);
#endif
        ul_mut_on_reset(ti, 1);
        ui.mph_pos = 0u;
    }
    if (t->p[P_LEVEL] < 80)
        t->p[P_LEVEL] = prev_level >= 80 ? prev_level : 100;
    t->p[P_MUTE] = 0;
    t->mw = 0u;
    if (song.master_q12 == 0) {
        if (ul_master_pot_sync <= 0) {
            song.master_q12 = master_of_pot(768u);
            ul_master_pot_sync = -1;
        } else {
            song.master_q12 = master_of_pot((uint32_t)ul_master_pot_sync);
        }
    }
    if (t->eng_req != old_eng || t->p[P_VOICE] != old_voice)
        panic_req |= (uint8_t)(1u << ti);
    fm1_irq_on();
    if (eff_mode == 2u) {
        fm6_set_patch(ti, b->fm6);
        fm6_slot[ti] = b->fm6_slot;
        fm6_own_ok &= (uint8_t)~(1u << ti);
        ui_message("PRESET RESET");
    }
    load_end(t);
    ul_base_skip = 0u;
    if (t == TSEL)
        sync_reload = 1;
    ui.force = 1;
    return 0u;
}

/* Universal Sound Morph & Mutate (ported from Guru-600 and extended to all 48 engines):
 * Interpolates parameters between A (track snapshot when leaving 0%) and B (preset or matching
 * user preset for the same engine). Switches step smoothly over 20..80%; P600 uses smooth p6m fades.
 * Mutate creates a controlled random variation wrapped in UNDO_SOUND (SAVE hold undoes it). */
static int up_eng_morph(uint32_t k, uint32_t eng, int16_t *p);
static void up_slot_label(char *out, uint32_t k);
static int16_t mph_a[P_COUNT], mph_bp[P_COUNT];
static uint8_t mph_a_locked;
static uint16_t mph_a_sel;

static int mph_switch(uint32_t i)
{
    const param_desc_t *d = track_desc(TSEL, i);
    return d->fmt == F_ENUM || d->fmt == F_ONOFF || d->max - d->min <= 3;
}
static uint32_t mph_rng(void)
{
    static uint32_t s = 0x6D727068u;
    s ^= fm1_ms * 747796405u + 2891336453u;
    s = s * 1664525u + 1013904223u;
    return s;
}
static uint32_t mph_b_limit(uint32_t eng) { return ENGINES[eng % NENGINES]->npresets + UP_SLOTS; }
static uint32_t mph_b_norm(uint32_t eng, uint32_t b)
{
    uint32_t np = ENGINES[eng % NENGINES]->npresets, tot = np + UP_SLOTS, n = 0;
    if (!tot)
        return 0u;
    b %= tot;
    while (n < tot) {
        if (b < np ? preset_orig(ENGINES[eng % NENGINES], b) == b : !up_eng_morph(b - np, eng, 0))
            return b;
        b = (b + 1u) % tot;
        n++;
    }
    return 0u;
}
static uint32_t mph_a_code(void);
static void mph_label(char *t, uint32_t c);
static void mph_apply(uint32_t pos)
{
    track_t *t = TSEL;
    uint32_t eng = t->eng_req % NENGINES, i;
    if (pos > 100u)
        pos = 100u;
    ui.mph_pos = (uint8_t)pos;
    for (i = 0; i < P_COUNT; i++) {
        int32_t a, b, v;
        const param_desc_t *d;
        if (param_kept(i))
            continue;
        if (eng != ENGI_P600 && i >= P_FM1_ATK && i <= P_FM4_LEVEL)
            continue;
        a = mph_a[i];
        b = mph_bp[i];
        d = track_desc(t, i);
        if (a == b) {
            t->p[i] = (int16_t)clamp(a, d->min, d->max);
            continue;
        }
        if (mph_switch(i)) {
            uint32_t thr = ul_ext.mph_wild ? 50u : (20u + (i * 37u) % 61u);
            v = (int32_t)(pos < thr ? a : b);
        } else {
            v = a + (b - a) * (int32_t)pos / 100;
        }
        t->p[i] = (int16_t)clamp(v, d->min, d->max);
    }
    memcpy(duell_mph_a, mph_a, sizeof duell_mph_a);
    memcpy(duell_mph_bp, mph_bp, sizeof duell_mph_bp);
    duell_mph_trk = pos ? ui.mph_trk : 0u;
    duell_mph_pos = ui.mph_pos;
    if (eng == ENGI_P600) {
        static const uint8_t F[5] = {P_E0, P_E0 + 2, P_FM2_REL, P_FM3_SUS, P_FM3_REL};
        p6m.t = 0;
        for (i = 0; i < 5u; i++) {
            p6m.a[i] = (uint8_t)mph_a[F[i]];
            p6m.b[i] = (uint8_t)mph_bp[F[i]];
            p6m.s[i] = (uint8_t)t->p[F[i]];
        }
        p6m.k = (uint16_t)(pos * 256u / 100u);
        p6m.t = pos ? t : 0;
    } else {
        p6m.t = 0;
    }
}
static void mph_set(uint32_t target, uint32_t pos)
{
    track_t *t = TSEL;
    uint32_t eng = t->eng_req % NENGINES, np = ENGINES[eng]->npresets;
    if (!mph_b_limit(eng))
        return;
    target = mph_b_norm(eng, target);
    if (pos > 100u)
        pos = 100u;
    if (!ui.mph_amt)
        ui.mph_amt = 40u;
    if (ui.mph_trk != song.sel + 1u || t->eng_req != ui.mph_aeng ||
        (!mph_a_locked && !ui.mph_pos && (t->preset != ui.mph_apre || t->user != ui.mph_auser))) {
        ui.mph_pos = 0u;
        ui.mph_trk = 0u;
        mph_a_locked = 0u;
    }
    if (!ui.mph_trk) {
        memcpy(mph_a, t->p, sizeof mph_a);
        ui.mph_trk = (uint8_t)(song.sel + 1u);
        ui.mph_aeng = t->eng_req;
        ui.mph_apre = t->preset;
        ui.mph_auser = t->user;
        mph_a_sel = (uint16_t)mph_a_code();
    }
    if (target != ui.mph_b || !ui.mph_pos) {
        memcpy(mph_bp, mph_a, sizeof mph_bp);
        if (target < np)
            preset_params(eng, target, mph_bp);
        else
            (void)up_eng_morph(target - np, eng, mph_bp);
    }
    ui.mph_b = (uint16_t)target;
    mph_apply(pos);
}
static void mph_a_snap(void)
{
    track_t *t = TSEL;
    uint32_t eng = t->eng_req % NENGINES, np = ENGINES[eng]->npresets;
    memcpy(mph_a, t->p, sizeof mph_a);
    ui.mph_trk = (uint8_t)(song.sel + 1u);
    ui.mph_aeng = t->eng_req;
    ui.mph_apre = t->preset;
    ui.mph_auser = t->user;
    mph_a_locked = 1u;
    mph_a_sel = (uint16_t)mph_a_code();
    if (!ui.mph_b && mph_b_limit(eng) > 1u)
        ui.mph_b = (uint16_t)mph_b_norm(eng, 1u);
    memcpy(mph_bp, mph_a, sizeof mph_bp);
    if (ui.mph_b < np)
        preset_params(eng, ui.mph_b, mph_bp);
    else if (ui.mph_b < np + UP_SLOTS)
        (void)up_eng_morph(ui.mph_b - np, eng, mph_bp);
    ui.mph_pos = 0u;
    duell_mph_trk = 0u;
    duell_mph_pos = 0u;
    ui.force = 1;
    ui_message("SNAP A LOCKED");
}
static void mph_a_step(int32_t steps)
{
    track_t *t = TSEL;
    uint32_t eng = t->eng_req % NENGINES, np = ENGINES[eng]->npresets, n = mph_b_limit(eng);
    uint32_t a, dir = steps < 0 ? (n ? n - 1u : 0u) : 1u;
    int32_t m = steps < 0 ? -steps : steps;
    if (!n || !steps)
        return;
    if (ui.mph_trk != song.sel + 1u || t->eng_req != ui.mph_aeng) {
        memcpy(mph_a, t->p, sizeof mph_a);
        ui.mph_trk = (uint8_t)(song.sel + 1u);
        ui.mph_aeng = t->eng_req;
        ui.mph_apre = t->preset;
        ui.mph_auser = t->user;
        mph_a_sel = (uint16_t)mph_a_code();
        mph_a_locked = 0u;
    }
    a = mph_a_sel % n;
    while (m-- > 0) {
        uint32_t tries = 0;
        do {
            a = (a + dir) % n;
            tries++;
        } while (tries < n && ((a < np && preset_orig(ENGINES[eng], a) != a) ||
                               (a >= np && up_eng_morph(a - np, eng, 0))));
    }
    mph_a_sel = (uint16_t)a;
    mph_a_locked = 0u;
    if (a < np)
        preset_params(eng, a, mph_a);
    else
        (void)up_eng_morph(a - np, eng, mph_a);
    if (!ui.mph_pos) {
        memcpy(mph_bp, mph_a, sizeof mph_bp);
        if (ui.mph_b < np)
            preset_params(eng, ui.mph_b, mph_bp);
        else
            (void)up_eng_morph(ui.mph_b - np, eng, mph_bp);
    }
    mph_apply(ui.mph_pos);
    ui.force = 1;
}
static void mph_a_label(char *out)
{
    if (ui.mph_trk == song.sel + 1u && TSEL->eng_req == ui.mph_aeng) {
        if (mph_a_locked) {
            str_cpy(out, "SNAP", 8);
            return;
        }
        mph_label(out, mph_a_sel);
        return;
    }
    mph_label(out, mph_a_code());
}
static uint32_t mph_a_code(void)
{
    uint32_t eng = TSEL->eng_req % NENGINES, np = ENGINES[eng]->npresets;
    return TSEL->user ? np + (TSEL->user - 1u) : (TSEL->preset < np ? TSEL->preset : 0u);
}
static uint32_t mph_b_step(int32_t steps)
{
    uint32_t eng = TSEL->eng_req % NENGINES, n = mph_b_limit(eng);
    uint32_t b = n ? ui.mph_b % n : 0u, dir = steps < 0 ? n - 1u : 1u;
    int32_t m = steps < 0 ? -steps : steps;
    if (!n)
        return 0u;
    while (m-- > 0) {
        uint32_t tries = 0;
        do {
            b = (b + dir) % n;
            tries++;
        } while (tries < n && ((b < ENGINES[eng]->npresets && preset_orig(ENGINES[eng], b) != b) ||
                               (b >= ENGINES[eng]->npresets && up_eng_morph(b - ENGINES[eng]->npresets, eng, 0))));
    }
    return b;
}
static void mph_label(char *t, uint32_t c)
{
    uint32_t eng = TSEL->eng_req % NENGINES, np = ENGINES[eng]->npresets;
    if (c >= np && c < np + UP_SLOTS)
        up_slot_label(t, c - np);
    else
        fmt_int(t, (int32_t)c + 1);
}
static int32_t mph_smart_step(const track_t *t, uint32_t id, int32_t cur, int32_t orig, uint32_t amt, int wild)
{
    const param_desc_t *d = track_desc(t, id);
    int32_t span = d->max - d->min, v = cur;
    if (span <= 0)
        return v;
    if (mph_switch(id)) {
        if (!wild)
            return v;
        if ((uint32_t)(mph_rng() % 384u) < amt)
            v = d->min + (int32_t)(mph_rng() % (uint32_t)(span + 1));
    } else {
        int32_t r = span * (int32_t)amt / 381 + 1;
        v += (int32_t)(mph_rng() % (uint32_t)(2 * r + 1)) - r;
    }
    v = clamp(v, d->min, d->max);
    if (!wild) {
        uint32_t eng = t->eng_req % NENGINES;
        uint32_t cut_id = duell_eng_cut_id(eng);
        if (id == P_ATK && v > (orig > 96 ? orig : 96)) v = orig > 96 ? orig : 96;
        if (id == P_SUS && v < (orig < 24 ? orig : 24)) v = orig < 24 ? orig : 24;
        if (id == P_DIST && v > orig + 40) v = orig + 40;
        if ((id == P_CHOR || id == P_DLY || id == P_REV) && v > 114) v = orig > 114 ? orig : 114;
        if (cut_id < P_COUNT && id == cut_id && v < (orig < 24 ? orig : 24)) v = orig < 24 ? orig : 24;
    }
    return v;
}
#include "unleashed/lote16/ul_mutator.c"
static void mph_mutate(void)
{
    track_t *t = TSEL;
    uint32_t k, eng = t->eng_req % NENGINES, amt = ui.mph_amt ? ui.mph_amt : 40u;
    uint32_t ti = trk_index(t);
    int wild = ul_ext.mph_wild != 0u;
    int chained = (ui.mph_trk == song.sel + 1u && ui.mph_pos > 0u);
    int16_t *dst = chained ? mph_bp : t->p;
    const int16_t *ref = chained ? mph_a : t->p;
    ui.mph_amt = (uint8_t)amt;
    if (!chained) {
        ul_mut_snapshot(ti);
        load_begin(t, UNDO_SOUND);
    }
    ul_mut_apply(t, dst, ref, ul_mut_sect, amt, wild);
    p6m.t = 0;
    if (chained) {
        for (k = 0; k < P_COUNT; k++) {
            const param_desc_t *pd = track_desc(t, k);
            int32_t v;
            if (param_kept(k) || (eng != ENGI_P600 && k >= P_FM1_ATK && k <= P_FM4_LEVEL))
                continue;
            if (mph_switch(k))
                v = (int32_t)(ui.mph_pos < (wild ? 50u : (20u + (k * 37u) % 61u)) ? mph_a[k] : mph_bp[k]);
            else
                v = mph_a[k] + (mph_bp[k] - mph_a[k]) * (int32_t)ui.mph_pos / 100;
            t->p[k] = (int16_t)clamp(v, pd->min, pd->max);
        }
        memcpy(duell_mph_bp, mph_bp, sizeof duell_mph_bp);
        ui_message("ROLL CHAINED");
    } else {
        char m[24];
        ul_base_skip = 1u;
        load_end(t);
        ul_base_skip = 0u;
        ui.mph_pos = 0u;
        if (!mph_a_locked)
            ui.mph_trk = 0u;
        duell_mph_trk = 0u;
        str_cpy(m, "MUT ", sizeof m);
        str_cpy(m + 4, UL_MUT_NAMES[ul_mut_sect % UL_MUT_SECT_N], sizeof m - 4);
        str_cpy(m + str_len(m), wild ? " (WILD)" : " (SMART)", sizeof m - str_len(m));
        ui_message(m);
    }
}
#endif

/* MIDI Program Change (1.5.1, #179 by renebohne): program n on track t, as the PRESETS list numbers the engine's sounds
 * from 0: its n-th preset, the aliases skipped (preset_orig), loaded as from there (the track's own settings kept, one
 * undo for a run of them). DRUM: its n-th KIT, the retired variants skipped (enum_orig); FM6: its presets (F1..F8),
 * then the voice bank's B1..B32 through SLOT as the knob loads them (fm6_poll; the rest of the sound stays), an empty
 * one ignored. A program past the last is ignored, not wrapped: a number is always the same sound */
static volatile uint8_t *const mpc_io = ui.mpc;
static void midi_pc_load(track_t *t, uint32_t n)
{
    uint32_t e = t->eng_req % NENGINES, k;
    if (e == ENGI_DRUM) {
        const param_desc_t *d = param_desc_of(e, P_E0);
        for (k = (uint32_t)d->min; k <= (uint32_t)d->max && (enum_orig(d, (int32_t)k) != (int32_t)k || n--); k++)
            ;
        if (k <= (uint32_t)d->max)
            t->p[P_E0] = (int16_t)k;
        return;
    }
    if (n >= preset_shown(e)) {
        int32_t s = (int32_t)(FM6_OWN + 1u + n - preset_shown(e));
        if (e == ENGI_FM6 && fm6_bank_slot(s) >= 0 && fm6_slot_ok(s))
            t->p[P_E7] = (int16_t)s;
        return;
    }
    for (k = 0; preset_orig(ENGINES[e], k) != k || n--; k++)   /* the n-th shown preset */
        ;
    apply_preset_to(t, k);
}
static void midi_pc_poll(void)                       /* main loop (ui_input) */
{
    uint32_t k, v;
    for (k = 0; k < NTRK; k++) {
        if (!ui.mpc[k])
            continue;
        fm1_irq_off();                               /* (the ISR may note another meanwhile) */
        v = ui.mpc[k];
        ui.mpc[k] = 0;
        fm1_irq_on();
        midi_pc_load(&trk[k], v & 127u);
        ui.force = 1;
    }
}

static void track_defaults(track_t *t)
{
    uint32_t i;
    for (i = 0; i < P_E0; i++)
        t->p[i] = TP[i].def;
    track_defaults_steps(t);
}

/* switch engine (its defaults + first preset) and say so */
static void select_engine(uint32_t e)
{
    set_engine(e);
    ui_say("ENGINE ", ENGINES[TSEL->eng_req]->name);
    ui.force = 1;
}

/* the presets of every engine (in ENGINE_ORDER), then the used user presets, as one list (the PRESETS knob and the
 * PRESETS page browse it) */
static uint32_t preset_all_pos(uint32_t *total)          /* list index of the selected track's preset */
{
    uint32_t n = 0, cur = 0, e, r;
    for (r = 0; r < NENG_SHOWN; r++) {                  /* (engines.c ENGINE_ORDER) */
        const engine_t *en = ENGINES[e = eng_vis(r)];
#if FELUCCA_UNLEASHED
        uint32_t ex = eng_init_extra(e);
        if (e == TSEL->eng_req) {
            if (ex && trk_init_flag[song.sel % NTRK])
                cur = n + preset_shown(e);
            else
                cur = n + (en->npresets ? preset_rank(en, preset_orig(en, TSEL->preset % en->npresets)) : 0u);
        }
        n += preset_shown(e) + ex;
#else
        if (e == TSEL->eng_req)
            cur = n + preset_rank(en, preset_orig(en, TSEL->preset % (en->npresets ? en->npresets : 1u)));
        n += preset_shown(e);
#endif
    }
    if (user_of(TSEL) < UP_SLOTS)
        cur = n + up_rank(user_of(TSEL));
#if FELUCCA_UNLEASHED
    n += up_count();
    {
        uint32_t lib_n = fs1_lib_count(), el = ext_lib_of(TSEL);
        if (el < lib_n)
            cur = n + el;
        n += lib_n;
    }
    *total = n;
#else
    *total = n + up_count();
#endif
    return cur;
}

/* list index n (< total) -> engine, *k its preset; NENGINES = user preset, *k its slot; NENGINES + 1 = ext library */
static uint32_t preset_all_at(uint32_t n, uint32_t *k)
{
    uint32_t e = 0, i, r;
#if FELUCCA_UNLEASHED
    for (r = 0; r < NENG_SHOWN && n >= eng_init_extra(eng_vis(r)) + preset_shown(eng_vis(r)); r++)
        n -= eng_init_extra(eng_vis(r)) + preset_shown(eng_vis(r));
#else
    for (r = 0; r < NENG_SHOWN && n >= preset_shown(eng_vis(r)); r++)
        n -= preset_shown(eng_vis(r));
#endif
    if (r == NENG_SHOWN) {
#if FELUCCA_UNLEASHED
        uint32_t uc = up_count();
        if (n < uc) {
            *k = up_nth(n);
            return NENGINES;
        }
        *k = n - uc;
        return NENGINES + 1u;
#else
        *k = up_nth(n);
        return NENGINES;
#endif
    }
    e = eng_vis(r);
#if FELUCCA_UNLEASHED
    if (eng_init_extra(e) && n >= preset_shown(e)) {
        *k = PRESET_INIT_SLOT;
        return e;
    }
#endif
    for (i = 0; preset_orig(ENGINES[e], i) != i || n--; i++)    /* the n-th shown preset */
        ;
    *k = i;
    return e;
}

/* PRESETS > LIST (KNOB 4): ALL, FAV (favorites.filter, as up to 1.1.5), or one category (1.2, Discussion #90: BASS ..
 * OTHER, category.c): the list mode 0 ALL, 1 FAV, 1 + CAT_* a category. The category is kept with the settings in a
 * byte no engine uses (ui_lcat: 0 = none; firmware before reads ALL there, and favorites.filter stays 0 / 1 for it, the
 * editor and backups); the PRESETS knob and page browse that list */
#if FELUCCA_UNLEASHED
/* ul_list_cat is declared in core.h (persisted in favorites.ul_factory[65][0], never aliasing favorites.factory[15][11]) */
#define LIST_N (1u + CAT2_N)                             /* ALL FAV INIT + 19 CAT2_* rich categories */
static const uint8_t LIST_CAT2_ORDER[CAT2_N - 1u] = {
    CAT2_INIT,
    CAT2_BASS, CAT2_LEAD, CAT2_PAD, CAT2_PLUCK, CAT2_KEYS, CAT2_DRUM, CAT2_FX,
    CAT2_BRASS, CAT2_CHORD, CAT2_POLY, CAT2_SEQ, CAT2_MPE, CAT2_PERC,
    CAT2_SPLIT, CAT2_VOCAL, CAT2_WIND, CAT2_STRING, CAT2_ORGAN,
    CAT2_OTHER
};
static uint32_t list_mode(void)
{
    uint32_t i;
    if (favorites.filter)
        return 1u;
    if (ul_list_cat && ul_list_cat < CAT2_N) {
        for (i = 0u; i < CAT2_N - 1u; i++)
            if (LIST_CAT2_ORDER[i] == ul_list_cat)
                return 2u + i;
    }
    return 0u;
}
static void list_set(uint32_t m)
{
    favorites.filter = m == 1u;
    ul_list_cat = (uint8_t)(m >= 2u && m < LIST_N ? LIST_CAT2_ORDER[m - 2u] : 0u);
}
static const char *list_name(uint32_t m)
{
    if (m == 0u) return "ALL";
    if (m == 1u) return "FAV";
    if (m - 2u < CAT2_N - 1u)
        return CAT2_NAME[LIST_CAT2_ORDER[m - 2u]];
    return "ALL";
}
static uint32_t sound_cat(uint32_t e, uint32_t k)
{
    if (k == PRESET_INIT_SLOT)
        return CAT2_INIT;
    if (e == NENGINES)
        return cat2_from_legacy(up_cat(k));
    if (e == NENGINES + 1u) {
        const ul_lib_meta_t *m = fs1_lib_meta(k);
        if (m && m->cat2 && m->cat2 < CAT2_N)
            return m->cat2;
        {
            const ul_ulp1_rec_t *r = fs1_lib_rec(k);
            return r ? cat2_from_legacy(cat_of_engine(r->engine)) : CAT2_OTHER;
        }
    }
    return preset_cat2(e, k);
}
static int list_keep(uint32_t e, uint32_t k)
{
    uint32_t m = list_mode();
    uint32_t cur_eng = TSEL->eng_req % NENGINES;
    uint32_t entry_eng = (e == NENGINES) ? up_engine(k) : (e == NENGINES + 1u) ? ENGI_SURGE : e;
    fav_ext_hash_fn = ul_ext_fav_hash_of;
    if (br_eng_only && entry_eng != cur_eng)
        return 0;
#ifdef PRESET_TAXONOMY_LUT_H
    if ((br_tax_cat || br_tax_sub || br_tax_tag) && e < NENGINES && k != PRESET_INIT_SLOT) {
        const ul_tax_entry_t *tx = ul_tax_lookup(entry_eng, k);
        if (!tx) return 0;
        if (br_tax_cat && (uint32_t)tx->cat_top + 1u != br_tax_cat) return 0;
        if (br_tax_sub && (uint32_t)tx->subcat + 1u != br_tax_sub) return 0;
        if (br_tax_tag && !((tx->tags >> (br_tax_tag - 1u)) & 1u)) return 0;
    }
#endif
    if (m == 0u)
        return 1;
    if (m == 1u)
        return favorite_has(e, k);
    if (m == 2u)
        return preset_is_init_entry(e, k) || (e == NENGINES + 1u && sound_cat(e, k) == CAT2_INIT);
    return k != PRESET_INIT_SLOT && sound_cat(e, k) == LIST_CAT2_ORDER[m - 2u];
}
#else
#define ui_lcat (favorites.factory[15][11])
#define LIST_N (1u + CAT_N)                              /* ALL FAV BASS LEAD PAD PLUCK KEYS DRUM FX OTHER */
static uint32_t list_mode(void) { return favorites.filter ? 1u : ui_lcat && ui_lcat < CAT_N ? 1u + ui_lcat : 0u; }
static void list_set(uint32_t m)
{
    favorites.filter = m == 1u;
    ui_lcat = (uint8_t)(m >= 2u && m < LIST_N ? m - 1u : 0u);
}
static const char *list_name(uint32_t m) { return m == 0u ? "ALL" : m == 1u ? "FAV" : CAT_NAME[(m - 1u) % CAT_N]; }
/* the category of list entry e, k (preset_all_at: NENGINES = user preset k) */
static uint32_t sound_cat(uint32_t e, uint32_t k) { return e == NENGINES ? up_cat(k) : preset_cat(e, k); }
static int list_keep(uint32_t e, uint32_t k)
{
    uint32_t m = list_mode();
    return m == 1u ? favorite_has(e, k) : m ? sound_cat(e, k) == m - 1u : 1;
}
#endif
/* the category of the sound track t plays: its user preset's, else its factory preset's (the NAME screen's default) */
static uint32_t track_cat(const track_t *t)
{
    uint32_t u = user_of(t);
#if FELUCCA_UNLEASHED
    if (u >= UP_SLOTS) {
        uint32_t el = ext_lib_of(t);
        if (el < fs1_lib_count()) {
            const ul_lib_meta_t *m = fs1_lib_meta(el);
            if (m && m->cat2)
                return cat2_to_legacy(m->cat2);
        }
    }
#endif
    return u < UP_SLOTS ? up_cat(u) : preset_cat(t->eng_req % NENGINES, t->preset);
}

#if FELUCCA_UNLEASHED
#define BR_MAX_CACHE 8192u
static const char BR_ALPHA[] = "_ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789-";
#define BR_ALPHA_N (sizeof(BR_ALPHA) - 1u)
static uint16_t br_list[BR_MAX_CACHE] __attribute__((section(".pool")));
static uint16_t br_n;

static int br_has_find(void)
{
    return br_find[0] || br_find[1] || br_find[2] || br_find[3];
}
static char br_up(char c) { return (c >= 'a' && c <= 'z') ? (char)(c - 32) : c; }

static void br_entry_name_cap(uint32_t e, uint32_t k, char *nm, uint32_t cap)
{
    if (!cap) return;
    if (e == NENGINES) {
        char ub[UL_PNAME_MAX];
        up_name(k, ub);
        str_cpy(nm, ub, cap);
    } else if (e == NENGINES + 1u) {
        const ul_lib_meta_t *m = fs1_lib_meta(k);
        const ul_ulp1_rec_t *r = fs1_lib_rec(k);
        if (m && m->full_name[0]) {
            str_cpy(nm, m->full_name, cap);
        } else if (r && r->name[0]) {
            uint32_t i, lim = cap - 1u;
            if (lim > 12u) lim = 12u;
            for (i = 0u; i < lim && r->name[i]; i++)
                nm[i] = r->name[i];
            nm[i] = 0;
        } else {
            str_cpy(nm, "PRESET", cap);
        }
    } else if (k == PRESET_INIT_SLOT) {
        str_cpy(nm, "INIT", cap);
    } else {
        str_cpy(nm, ENGINES[e]->presets[k].name, cap);
    }
}

static void br_entry_name(uint32_t e, uint32_t k, char *nm)
{
    br_entry_name_cap(e, k, nm, UL_PNAME_MAX);
}

static uint32_t ul_ext_fav_hash_of(uint32_t idx)
{
    const ul_lib_meta_t *m = fs1_lib_meta(idx);
    const ul_ulp1_rec_t *r = fs1_lib_rec(idx);
    if (m && m->full_name[0])
        return fav_fnv1a_32(m->full_name);
    if (r && r->name[0]) {
        char nm[16];
        uint32_t i;
        for (i = 0u; i < 12u && r->name[i]; i++)
            nm[i] = r->name[i];
        nm[i] = 0;
        return fav_fnv1a_32(nm);
    }
    return 0u;
}

static int br_str_has(const char *hay, const char *q, uint32_t ql)
{
    uint32_t i, j;
    if (!hay || !hay[0]) return 0;
    for (i = 0; hay[i]; i++) {
        for (j = 0; j < ql && hay[i + j]; j++)
            if (br_up(hay[i + j]) != q[j]) break;
        if (j == ql) return 1;
    }
    return 0;
}

static int br_name_matches(uint32_t e, uint32_t k, const char *nm)
{
    char q[4];
    uint32_t ql = 0u, i;
    for (i = 0; i < 4u; i++) {
        uint8_t idx = br_find[i];
        if (idx > 0u && idx < BR_ALPHA_N)
            q[ql++] = BR_ALPHA[idx];
    }
    if (!ql) return 1;
    if (br_str_has(nm, q, ql))
        return 1;
    if (e == NENGINES + 1u) {
        const ul_lib_meta_t *m = fs1_lib_meta(k);
        if (m) {
            if (br_str_has(m->full_name, q, ql)) return 1;
            if (br_str_has(m->author, q, ql)) return 1;
            if (br_str_has(m->tags, q, ql)) return 1;
        }
    }
    return 0;
}

static int br_cmp_raw(uint16_t ia, uint16_t ib)
{
    uint32_t ka, kb, ea = preset_all_at(ia, &ka), eb = preset_all_at(ib, &kb), i = 0u;
    char na[36], nb[36];
    if (br_eng_only) {
        int a_init = preset_is_init_entry(ea, ka);
        int b_init = preset_is_init_entry(eb, kb);
        if (a_init != b_init) return a_init ? -1 : 1;
    }
    br_entry_name_cap(ea, ka, na, sizeof na);
    br_entry_name_cap(eb, kb, nb, sizeof nb);
    while (na[i] && nb[i]) {
        int32_t ca = (uint8_t)br_up(na[i]), cb = (uint8_t)br_up(nb[i]);
        if (ca != cb) return ca - cb;
        i++;
    }
    if (na[i] != nb[i]) return na[i] ? 1 : -1;
    return ia < ib ? -1 : ia > ib ? 1 : 0;
}

static uint32_t br_calc_sig(uint32_t all)
{
    uint32_t m = list_mode(), h = 2166136261u, i;
    h = (h ^ all) * 16777619u;
    h = (h ^ m) * 16777619u;
    h = (h ^ (uint32_t)br_sort_az) * 16777619u;
    h = (h ^ (uint32_t)br_eng_only) * 16777619u;
    h = (h ^ (uint32_t)br_tax_cat) * 16777619u;
    h = (h ^ (uint32_t)br_tax_sub) * 16777619u;
    h = (h ^ (uint32_t)br_tax_tag) * 16777619u;
    h = (h ^ (uint32_t)(TSEL->eng_req % NENGINES)) * 16777619u;
    for (i = 0; i < 4u; i++) h = (h ^ br_find[i]) * 16777619u;
    h = (h ^ up_gen) * 16777619u;
    if (m == 1u) {
        const uint8_t *raw = (const uint8_t *)&favorites;
        uint32_t nb = (uint32_t)sizeof(favorites);
        for (i = 0u; i + 4u <= nb; i += 4u) {
            uint32_t w = (uint32_t)raw[i] | ((uint32_t)raw[i + 1u] << 8) |
                         ((uint32_t)raw[i + 2u] << 16) | ((uint32_t)raw[i + 3u] << 24);
            h = (h ^ w) * 16777619u;
        }
    }
    return h | 1u;
}

static void br_rebuild(uint32_t all)
{
    static const uint16_t gaps[8] = {701, 301, 132, 57, 23, 10, 4, 1};
    uint32_t sig = br_calc_sig(all), i, g;
    int has_f = br_has_find();
    if (sig == br_sig) return;
    br_sig = sig;
    br_n = 0u;
    for (i = 0; i < all && br_n < BR_MAX_CACHE; i++) {
        uint32_t k, e = preset_all_at(i, &k);
        if (!list_keep(e, k)) continue;
        if (has_f) {
            char nm[UL_PNAME_MAX];
            br_entry_name_cap(e, k, nm, sizeof nm);
            if (!br_name_matches(e, k, nm)) continue;
        }
        br_list[br_n++] = (uint16_t)i;
    }
    if (br_sort_az && br_n > 1u) {
        for (g = 0; g < 8u; g++) {
            uint32_t gap = gaps[g];
            if (gap >= br_n) continue;
            for (i = gap; i < br_n; i++) {
                uint16_t tmp = br_list[i];
                uint32_t j = i;
                while (j >= gap && br_cmp_raw(br_list[j - gap], tmp) > 0) {
                    br_list[j] = br_list[j - gap];
                    j -= gap;
                }
                br_list[j] = tmp;
            }
        }
    }
}

static uint32_t preset_pos(uint32_t *total)
{
    uint32_t all, current = preset_all_pos(&all), i;
    if (!list_mode() && !br_sort_az && !br_has_find() && !br_eng_only && !br_tax_cat && !br_tax_sub && !br_tax_tag) { *total = all; return current; }
    br_rebuild(all);
    *total = br_n;
    for (i = 0; i < br_n; i++)
        if (br_list[i] == current) return i;
    return br_n;
}
static uint32_t preset_at(uint32_t n, uint32_t *k)
{
    uint32_t all;
    if (!list_mode() && !br_sort_az && !br_has_find() && !br_eng_only && !br_tax_cat && !br_tax_sub && !br_tax_tag) return preset_all_at(n, k);
    preset_all_pos(&all);
    br_rebuild(all);
    if (n < br_n) return preset_all_at(br_list[n], k);
    *k = UP_SLOTS;
    return NENGINES;
}
#else
static uint32_t preset_pos(uint32_t *total)
{
    uint32_t all, current = preset_all_pos(&all), n = 0, pos = 0xFFFFFFFFu;
    if (!list_mode()) { *total = all; return current; }
    for (uint32_t i = 0; i < all; i++) {
        uint32_t k, e = preset_all_at(i, &k);
        if (!list_keep(e, k)) continue;
        if (i == current) pos = n;
        n++;
    }
    *total = n;
    return pos == 0xFFFFFFFFu ? n : pos; /* current sound need not be in the list */
}
static uint32_t preset_at(uint32_t n, uint32_t *k)
{
    uint32_t all;
    if (!list_mode()) return preset_all_at(n, k);
    preset_all_pos(&all);
    for (uint32_t i = 0; i < all; i++) {
        uint32_t e = preset_all_at(i, k);
        if (list_keep(e, *k) && !n--) return e;
    }
    *k = UP_SLOTS;
    return NENGINES;
}
#endif
static int preset_favorite(void)
{
    uint32_t k = user_of(TSEL);
#if FELUCCA_UNLEASHED
    fav_ext_hash_fn = ul_ext_fav_hash_of;
    if (k >= UP_SLOTS) {
        uint32_t el = ext_lib_of(TSEL);
        if (trk_init_flag[song.sel % NTRK])
            return 0;
        if (el < fs1_lib_count())
            return favorite_has(NENGINES + 1u, el);
    }
#endif
    return favorite_has(k < UP_SLOTS ? NENGINES : TSEL->eng_req,
                        k < UP_SLOTS ? k : TSEL->preset);
}
/* #197: a settings change made by a knob (PRESETS > LIST, the FAV mark on PRESETS and in the EDIT layer) is written
 * later, as MENU's are when it closes: a write erases a flash sector with the interrupts off (~40 ms), which stops the
 * LED scan (every LED but one column's goes dark: a flash of the whole panel) and the audio. Written once the view it
 * was made in is left (another page, HOME, a layer opened or let go, the MENU) or after SET_LATER_MS without panel
 * input (ui.c scrn.idle; the autosave's wait), never on every detent; settings_poll still waits for the transport */
#define SET_LATER_MS 10000u
static struct { uint8_t on, page, home, layer; } set_later __attribute__((section(".pool")));   /* (.bss as before) */
static void settings_later(void)
{
    set_later.on = 1;
    set_later.page = ui.page;
    set_later.home = ui.home;
    set_later.layer = ui.layer;
}
static void settings_later_poll(void)                  /* ui_input, every pass */
{
    if (set_later.on && (set_later.page != ui.page || set_later.home != ui.home || set_later.layer != ui.layer ||
                         ui.menu || fm1_ms - scrn.idle >= SET_LATER_MS)) {
        set_later.on = 0;
        settings_save();
    }
}
static void preset_mark(int on)
{
    uint32_t k = user_of(TSEL);
    uint32_t fe = k < UP_SLOTS ? NENGINES : TSEL->eng_req;
    uint32_t fp = k < UP_SLOTS ? k : TSEL->preset;
#if FELUCCA_UNLEASHED
    fav_ext_hash_fn = ul_ext_fav_hash_of;
    if (k >= UP_SLOTS) {
        uint32_t el = ext_lib_of(TSEL);
        if (trk_init_flag[song.sel % NTRK]) {
            ui_message("SAVE INIT FIRST");
            return;
        }
        if (el < fs1_lib_count()) {
            fe = NENGINES + 1u;
            fp = el;
        }
    }
#endif
    if (favorite_set(fe, fp, on)) {
#if FELUCCA_UNLEASHED
        br_sig = 0u;
#endif
        ui.force = 1;
        settings_later();
    }
}

/* the pattern the selected track's sound suggests: its index in the SAVE > PHRASES list, or -1. A factory
 * preset's PAT(n); a user preset that holds a pattern: that one ("U07") */
static int32_t preset_pat_hint(void)
{
    const engine_t *e = ENGINES[TSEL->eng_req % NENGINES];
    uint32_t u = user_of(TSEL);
    if (u < UP_SLOTS)
#if FELUCCA_UNLEASHED
        return up_has_pat(u) ? (int32_t)(NPATTERNS + N_UL_SEQ_PHRASES + up_pat_rank(u)) : -1;
#else
        return up_has_pat(u) ? (int32_t)(NPATTERNS + up_pat_rank(u)) : -1;
#endif
#if FELUCCA_UNLEASHED
    if (trk_init_flag[song.sel % NTRK] || ext_lib_of(TSEL) < fs1_lib_count())
        return -1;
#endif
    if (!e->npresets)
        return -1;
    u = e->presets[TSEL->preset % e->npresets].pat;
    return u && u <= NPATTERNS ? (int32_t)u - 1 : -1;
}

static void preset_hinted(void)                     /* after a sound load: SAVE > PHRASES starts at the suggested pattern */
{
#if FELUCCA_UNLEASHED
    if ((!ui.home && cur_page()->graph == GR_PATS) || ul_phr_prev.active) {
        ui.force = 1;
        return;
    }
    if (ul_phr_genre != 0u) {
        ui.force = 1;
        return;
    }
#endif
    int32_t h;
    if ((h = preset_pat_hint()) >= 0)
        ui.ppick = (uint8_t)h;
    ui.force = 1;
}

static void preset_go(uint32_t n)                    /* load list index n into the selected track (the sound only) */
{
    uint32_t k, e = preset_at(n, &k);
    if (e == NENGINES) {
#if FELUCCA_UNLEASHED
        trk_init_flag[song.sel % NTRK] = 0u;
        trk_ext_lib[song.sel % NTRK] = 0u;
#endif
        up_load(k);
#if FELUCCA_UNLEASHED
    } else if (e == NENGINES + 1u) {
        if (fs1_lib_apply(TSEL, k)) {
            uint32_t ti = song.sel % NTRK;
            trk_init_flag[ti] = 0u;
            trk_ext_lib[ti] = (uint16_t)(k + 1u);
            ul_preset_base[ti].ext_lib = trk_ext_lib[ti];
        }
    } else if (k == PRESET_INIT_SLOT) {
        ul_keep_browser_filter = 1u;
        preset_load_init_of(TSEL, e);
        ul_keep_browser_filter = 0u;
#endif
    } else {
        if (e != TSEL->eng_req) {
#if FELUCCA_UNLEASHED
            ul_keep_browser_filter = 1u;
#endif
            select_engine(e);
#if FELUCCA_UNLEASHED
            ul_keep_browser_filter = 0u;
#endif
        }
        apply_preset(k);
    }
    preset_hinted();
}

/* the EDIT layer's KNOB 2 (ui_layer.c): the selected track's engine only: its factory presets, then the used user presets
 * made with it (slot order). List index of the current sound; *total the length */
static uint32_t eng_list_pos(uint32_t *total)
{
    const engine_t *en = ENGINES[TSEL->eng_req % NENGINES];
    uint32_t e = TSEL->eng_req % NENGINES, np = preset_shown(e), u = user_of(TSEL), k, n = 0;
#if FELUCCA_UNLEASHED
    uint32_t ex = eng_init_extra(e);
    uint32_t cur = (ex && trk_init_flag[song.sel % NTRK]) ? np :
                   (np ? preset_rank(en, preset_orig(en, TSEL->preset % en->npresets)) : 0u);
    np += ex;
#else
    uint32_t cur = np ? preset_rank(en, preset_orig(en, TSEL->preset % en->npresets)) : 0u;   /* (#124: the aliases
                                        * skipped, as on PRESETS: SAMPLE 1 loads as 0, so counting it stuck KNOB 2) */
#endif
    for (k = 0; k < UP_SLOTS; k++)
        if (up_used(k) && up_engine(k) == e) {
            if (k == u)
                cur = np + n;
            n++;
        }
    *total = np + n;
    return cur;
}

static void eng_list_step(int32_t direction)         /* the next / previous sound of the engine (wraps) */
{
    uint32_t total, cur = eng_list_pos(&total), e = TSEL->eng_req % NENGINES, np = preset_shown(e), k, n;
#if FELUCCA_UNLEASHED
    uint32_t ex = eng_init_extra(e);
    np += ex;
#endif
    if (total < 2u)
        return;
    n = (cur + (direction > 0 ? 1u : total - 1u)) % total;
    if (n < np) {
#if FELUCCA_UNLEASHED
        if (ex && n == np - 1u) {
            preset_load_init_of(TSEL, e);
            preset_hinted();
            return;
        }
#endif
        for (k = 0; preset_orig(ENGINES[e], k) != k || n--; k++)   /* the n-th shown preset */
            ;
        apply_preset(k);
    } else {
        n -= np;
        for (k = 0; k < UP_SLOTS; k++)
            if (up_used(k) && up_engine(k) == e && !n--) {
#if FELUCCA_UNLEASHED
                trk_init_flag[song.sel % NTRK] = 0u;
                trk_ext_lib[song.sel % NTRK] = 0u;
#endif
                up_load(k);
                break;
            }
    }
    preset_hinted();
}

static void preset_step(int32_t direction)
{
    uint32_t total, cur = preset_pos(&total);
    if (!total) { ui_message(list_mode() == 1u ? "NO FAVORITES" : "NO SOUNDS IN LIST"); return; }
    preset_go(cur >= total ? (direction > 0 ? 0 : total - 1) :
              (cur + (direction > 0 ? 1u : total - 1u)) % total);
}
#if FELUCCA_UNLEASHED
static void ul_preset_step_active_list(int32_t direction)
{
    uint32_t g = ui.home ? 0u : cur_page()->graph;
    if (g == GR_BROWSE || g == GR_BFIND) {
        preset_step(direction);
        return;
    }
    if (br_sort_az) {
        uint8_t saved_eng_only = br_eng_only;
        uint8_t saved_fav = favorites.filter;
        uint8_t saved_cat = ul_list_cat;
        uint8_t saved_find[4];
        memcpy(saved_find, br_find, sizeof(saved_find));
        br_eng_only = 1u;
        favorites.filter = 0u;
        ul_list_cat = 0u;
        memset(br_find, 0, sizeof(br_find));
        br_sig = 0u;
        preset_step(direction);
        br_eng_only = saved_eng_only;
        favorites.filter = saved_fav;
        ul_list_cat = saved_cat;
        memcpy(br_find, saved_find, sizeof(br_find));
        br_sig = 0u;
        return;
    }
    eng_list_step(direction);
}
#endif
static void preset_jump(int32_t direction, uint32_t by)
{
    uint32_t total, cur = preset_pos(&total), step;
    if (by <= 1u) { preset_step(direction); return; }
    if (!total) { ui_message(list_mode() == 1u ? "NO FAVORITES" : "NO SOUNDS IN LIST"); return; }
    step = by % total;
    preset_go(cur >= total ? (direction > 0 ? (by - 1u) % total : total - 1u - (by - 1u) % total) :
              (cur + (direction > 0 ? step : total - step)) % total);
}

/* Dynamic nrows display rows (7 on 240x240). FAV and a category use a bounded window, not a repeating carousel.
 * Return total for an empty row; a current sound not in the list shows the start. */
static uint32_t preset_visible_n(uint32_t cur, uint32_t total, uint32_t row, uint32_t nrows)
{
    uint32_t first, last, half;
    if (!total || !nrows || row >= nrows) return total;
    half = nrows / 2u;
#if FELUCCA_UNLEASHED
    if (!list_mode() && !br_has_find() && !br_sort_az && total >= nrows)
#else
    if (!list_mode() && total >= nrows)
#endif
        return (cur + total + row - half) % total;
    first = cur < total && cur > half ? cur - half : 0u;
    last = total > nrows ? total - nrows : 0u;
    if (first > last) first = last;
    return first + row < total ? first + row : total;
}

static uint32_t preset_visible(uint32_t cur, uint32_t total, uint32_t row)
{
    return preset_visible_n(cur, total, row, 7u);
}

static uint32_t ui_bank_base(void)
{
#if FELUCCA_UNLEASHED
    return (NTRK > 4u && ui.trk_bank) ? 4u : 0u;
#else
    return 0u;
#endif
}
static uint32_t ui_bank_trk(uint32_t k)
{
    return (ui_bank_base() + (k & 3u)) % NTRK;
}
static void ui_trk_bank_toggle(void)
{
#if FELUCCA_UNLEASHED
    if (NTRK > 4u) {
        ui.trk_bank ^= 1u;
        ui.force = 1;
    }
#endif
}

/* HOME: the track KNOB k edits (MENU > HOME LEVELS, 1.5: track k in active bank; else the selected one) and what: the engine's four
 * main parameters, or (LEVELS) the track's LEVEL, as the GLO layer's knobs */
/* HOME: unified 8-slot knob resolver across Row 1 (0..3) and Row 2 (4..7).
 * Modes: UL_HOME_8ENG = P_E0..P_E7, UL_HOME_4P4 = eng knob[0..3] + ATK/REL/DIST/REV,
 * UL_HOME_MIX = eng knob[0..3] + T1..T4 LEVEL (legacy). */
#if FELUCCA_UNLEASHED
static uint32_t ul_home_slot_param(uint32_t slot8, track_t **out_trk, int *out_is_lvl)
{
    static const uint32_t PERF4[4] = { P_ATK, P_REL, P_DIST, P_REV };
    uint32_t s = slot8 & 7u;
    if (out_is_lvl) *out_is_lvl = 0;
    if (home_levels()) {
        if (s < 4u) {
            if (out_trk) *out_trk = &trk[ui_bank_trk(s)];
            if (out_is_lvl) *out_is_lvl = 1;
            return (uint32_t)P_LEVEL;
        }
        if (out_trk) *out_trk = TSEL;
        return (uint32_t)(P_E0 + (s - 4u));
    }
    if (ul_home_knob_mode == UL_HOME_8ENG) {
        if (out_trk) *out_trk = TSEL;
        return (uint32_t)(P_E0 + s);
    }
    if (ul_home_knob_mode == UL_HOME_4P4) {
        if (out_trk) *out_trk = TSEL;
        if (s < 4u) return ENGINES[TSEL->eng_req % NENGINES]->knob[s];
        return PERF4[s - 4u];
    }
    /* UL_HOME_MIX */
    if (s < 4u) {
        if (out_trk) *out_trk = TSEL;
        return ENGINES[TSEL->eng_req % NENGINES]->knob[s];
    }
    if (out_trk) *out_trk = &trk[ui_bank_trk(s - 4u)];
    if (out_is_lvl) *out_is_lvl = 1;
    return (uint32_t)P_LEVEL;
}
static track_t *home_trk(uint32_t k)
{
    track_t *ht = TSEL;
    (void)ul_home_slot_param(k & 3u, &ht, 0);
    return ht;
}
static const param_desc_t *home_param(uint32_t k, int16_t **vp)
{
    track_t *ht = TSEL;
    uint32_t id = ul_home_slot_param(k & 3u, &ht, 0);
    *vp = &ht->p[id];
    return track_desc(ht, id);
}
#else
static track_t *home_trk(uint32_t k) { return home_levels() ? &trk[ui_bank_trk(k)] : TSEL; }
static const param_desc_t *home_param(uint32_t k, int16_t **vp)
{
    uint32_t id = home_levels() ? (uint32_t)P_LEVEL : ENGINES[TSEL->eng_req % NENGINES]->knob[k & 3u];
    *vp = &home_trk(k)->p[id];
    return track_desc(home_trk(k), id);
}
#endif

/* select track i (KNOB 1 on TRACKS, the editor): its sound, pages and pattern from now on */
static void track_select(uint32_t i)
{
    if (i >= NTRK || i == song.sel)
        return;
    song.sel = (uint8_t)i;
#if FELUCCA_UNLEASHED
    ui.trk_bank = (NTRK > 4u && i >= 4u) ? 1u : 0u;
#endif
    ui.entry_open = 0;
    ui.hot_t = 0;
    ui.ev_keep = 0;                              /* (AUTOMATION: a row kept at its default was the other track's) */
    ui.cursor = 0;
    ui.bank = 0;
    follow.hold = 0;                             /* (1.6, #242: the roll follows the new track's playhead) */
    sync_reload = 1;
    ui.force = 1;
}

#include "ui_slice.c"                             /* EDIT > SLICES: SLICE's slices by hand (an action page too) */
#include "ui_events.c"                            /* SEQ > AUTOMATION: locks, events, CHANCE, RATCH as a list (an action page) */
#include "midi_learn.c"                           /* MIDI LEARN (1.5): GLO + D4, a knob, a CC */

/* ---------------------------------------------------- action pages --- */
/* Pages whose purpose is an action (SAVE > USER, PHRASES, PROJECT, TOOLS, EDIT > SLICES, SEQ > AUTOMATION): the knobs pick,
 * OCT+ does it, OCT- cancels the picked action or goes HOME (ui_input.c). There OCT- / OCT+ do not
 * shift the octave */
static int go_id(uint32_t id) { return id == G_LOAD || id == G_SAVE || id == G_CLRSEQ || id == G_INITSND; }

static uint32_t act_cols(void)                   /* the columns that are actions, a bit each; 0 = not such a page */
{
    const page_t *pg = cur_page();
    uint32_t c, m = 0;
    if (ui.home)
        return 0;
    if (pg->graph == GR_EVENTS) return 16u;     /* AUTOMATION: no knob is an action; OCT+ by the row (ev_oct) */
    if (pg->graph == GR_TOOLS) return 15u;
    if (pg->graph == GR_SONG)
        return 1u;                               /* PLAY / STOP (also the PLAY button) */
    if (pg->graph == GR_PATS)
#if FELUCCA_UNLEASHED
        return 0u;
#else
        return 2u;                               /* LOAD */
#endif
    if (pg->graph == GR_USER)
        return 14u;                              /* LOAD ERASE SAVE */
    if (pg->graph == GR_SLICES)
        return slice_page_ok() ? 12u : 0u;       /* SPLIT JOIN (a SLICE track only) */
    if (pg->graph == GR_SLOTS)
        return 14u;                              /* PROJECT: ERASE (1.5.5, #199) LOAD SAVE */
#if FELUCCA_UNLEASHED
    if (pg->graph == GR_FILES)
        return 12u;                              /* FILES: LOAD (col 2), SAVE (col 3) */
    if (pg->graph == GR_BFIND)
        return 16u;                              /* PRST FIND: OCT+ toggles A-Z/ORIG, OCT- clears search */
    if (pg->graph == GR_MORPH)
        return 8u;                               /* MORPH: OCT+ runs MUTATE (col 3) */
    if (pg->graph == GR_CHORD)
        return chord_kit(TSEL) ? 0u : 8u;        /* CHORD: LEARN / KEEP (col 3, preserving LATCH on col 2) */
#endif
    if (pg->scope == SC_GLOBAL)
        for (c = 0; c < 4u; c++)
            if (go_id(pg->id[c]))
                m |= 1u << c;
    return m;
}

/* the action OCT+ does: its column + 1, 0 = none picked yet (PHRASES has LOAD only) */
static uint32_t act_col(void)
{
    if (!ui.home && cur_page()->graph == GR_SONG) return 1u;
    if (!ui.home && cur_page()->graph == GR_EVENTS) return 5u;
#if FELUCCA_UNLEASHED
    if (!ui.home && cur_page()->graph == GR_MORPH) return 4u;
    if (!ui.home && cur_page()->graph == GR_BFIND) return 5u;
#endif
    return !ui.home && cur_page()->graph == GR_PATS ? 2u : ui.act;
}

static const char *act_name(uint32_t c)          /* column c's action (the footer hint) */
{
    static const char *const UP_GO[3] = {"LOAD", "ERASE", "SAVE"};
    uint32_t id = cur_page()->id[c & 3u];
    if (cur_page()->graph == GR_EVENTS) return ev_act_name();
    if (cur_page()->graph == GR_TOOLS) {
        static const char *const actions[] = {"CLEAR", "INIT", "DELETE", "CLEAR"};
        return (c & 3u) == 1u && ui.tl_clean ? "CLEAN" : actions[c & 3u];   /* (1.5.5: KNOB 2 on: CLEAN INIT) */
    }
    if (cur_page()->graph == GR_SONG)
        return song.playing || chain_busy() ? "STOP" : "PLAY";
    if (cur_page()->graph == GR_PATS)
        return "LOAD";
    if (cur_page()->graph == GR_USER)
        return UP_GO[(c + 2u) % 3u];
    if (cur_page()->graph == GR_SLICES)
        return c == 3u ? "JOIN" : "SPLIT";
    if (cur_page()->graph == GR_SLOTS && (c & 3u) == 1u)
        return "ERASE";
#if FELUCCA_UNLEASHED
    if (cur_page()->graph == GR_FILES)
        return c == 2u ? "LOAD" : "SAVE";
    if (cur_page()->graph == GR_BFIND)
        return br_sort_az ? "ORIG" : "A-Z";
    if (cur_page()->graph == GR_MORPH)
        return "MUTATE";
    if (cur_page()->graph == GR_CHORD)
        return ui.cl_on ? "KEEP" : "LEARN";
#endif
    return id == G_CLRSEQ ? "CLEAR" : id == G_INITSND ? "INIT" : id == G_LOAD ? "LOAD" : "SAVE";
}

/* the picked action would do something now (OCT+ breathes): another pattern, a used slot, stopped for
 * a flash write, steps to clear */
static int act_ready(void)
{
    uint32_t c = act_col(), s = song.sel, id;
    if (!c--)
        return 0;
    if (cur_page()->graph == GR_EVENTS) return ev_act_ready();
    if (cur_page()->graph == GR_TOOLS)                  /* one case per column: CLEAR PAT, INIT, DELETE ROW, CLEAR SONG */
        return !chain_busy() && (c == 0u ? !seq_is_empty(TSEL) || motion_count(TSEL) : c == 1u ? 1 :
                                 c == 2u ? ui.song_row < chain_config.count : chain_config.count != 0u);
    if (cur_page()->graph == GR_SONG)
        return song.playing || chain_busy() || chain_config.count;
    if (cur_page()->graph == GR_PATS) {
#if FELUCCA_UNLEASHED
        return pat_last[s] != pat_pick_global() + 1u || steps_sig(TSEL) != pat_sig[s];
#else
        return pat_last[s] != pat_pick() + 1u || steps_sig(TSEL) != pat_sig[s];
#endif
    }
    if (cur_page()->graph == GR_USER)
        return c == 3u ? !song.playing : up_used(ui.uslot) && (c == 1u || !song.playing);
#if FELUCCA_SLICE
    if (cur_page()->graph == GR_SLICES)
        return slice_act_ready(c);
#endif
    if (cur_page()->graph == GR_SLOTS && c == 1u)       /* PROJECT ERASE: a used slot, stopped */
        return !song.playing && project_used((uint32_t)song.g[G_SLOT] - 1u);
#if FELUCCA_UNLEASHED
    if (cur_page()->graph == GR_FILES)
        return fs1_ui_avail() && (c == 3u ? !song.playing : fs1_ui_cur() < fs1_ui_count() && !chain_busy());
    if (cur_page()->graph == GR_MORPH || cur_page()->graph == GR_BFIND)
        return 1;
#endif
    id = cur_page()->id[c & 3u];
    if (id == G_LOAD)
        return project_used((uint32_t)song.g[G_SLOT] - 1u);
    if (id == G_SAVE)
        return !song.playing;
    if (id == G_CLRSEQ)
        return !seq_is_empty(TSEL);
    return 1;
}
#if FELUCCA_UNLEASHED
#include "unleashed/lote13/ul_view.c"
#endif
