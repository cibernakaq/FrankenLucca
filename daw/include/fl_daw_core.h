/* SPDX-License-Identifier: GPL-3.0-only
 * Shared native C core interface for FrankenLucca Unleashed DAW plugins
 * (CLAP / LV2 / VST3). Compiles Felucca Unleashed firmware natively at 44.1 kHz
 * with 4-point Lagrange host-rate resampling, multi-core worker pool, MIDI + 8 Macro CCs (56..63),
 * SysEx ED_CRV 112-115, .f11 / .u1p state serialization, and 240x180 / 480x360 / 800x600 framebuffer render hook. */
#pragma once

#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef struct fl_daw_ctx fl_daw_t;

enum {
    FL_DAW_PARAM_MACRO0 = 0, /* CC 56 .. 63 -> Macro 0 .. 7 (-100 .. +100) */
    FL_DAW_PARAM_MACRO1 = 1,
    FL_DAW_PARAM_MACRO2 = 2,
    FL_DAW_PARAM_MACRO3 = 3,
    FL_DAW_PARAM_MACRO4 = 4,
    FL_DAW_PARAM_MACRO5 = 5,
    FL_DAW_PARAM_MACRO6 = 6,
    FL_DAW_PARAM_MACRO7 = 7,
    FL_DAW_PARAM_TRACK  = 8, /* Active track 0..3 */
    FL_DAW_PARAM_ENGINE = 9, /* Active track engine 0..NENGINES-1 */
    FL_DAW_PARAM_MASTER = 10,/* Master level 0..1023 */
    FL_DAW_PARAM_BPM    = 11,/* Tempo 40..240 BPM */
    FL_DAW_PARAM_COUNT  = 12
};

/* Lifecycle */
fl_daw_t *fl_daw_create(double host_sample_rate);
void      fl_daw_destroy(fl_daw_t *ctx);
void      fl_daw_activate(fl_daw_t *ctx, double host_sample_rate);
void      fl_daw_deactivate(fl_daw_t *ctx);
void      fl_daw_reset(fl_daw_t *ctx);

/* Audio rendering (stereo float32 non-interleaved, with automatic resampling if != 44100 Hz) */
void      fl_daw_push_audio_in_f32(fl_daw_t *ctx, const float *in_l, const float *in_r, uint32_t frames);
void      fl_daw_process(fl_daw_t *ctx, float *out_l, float *out_r, uint32_t frames);

/* MIDI & SysEx input / output */
void      fl_daw_midi_msg(fl_daw_t *ctx, uint8_t status, uint8_t d1, uint8_t d2);
void      fl_daw_sysex_in(fl_daw_t *ctx, const uint8_t *data, uint32_t len);
uint32_t  fl_daw_peek_sysex_len(const fl_daw_t *ctx);
uint32_t  fl_daw_pop_sysex(fl_daw_t *ctx, uint8_t *out_buf, uint32_t max_len);

/* Parameters (8 Macros + Track + Engine + Master + BPM) */
double    fl_daw_get_param(const fl_daw_t *ctx, uint32_t id);
void      fl_daw_set_param(fl_daw_t *ctx, uint32_t id, double val);
void      fl_daw_param_bounds(uint32_t id, double *out_min, double *out_max, double *out_def);
const char *fl_daw_param_name(uint32_t id);

/* Project (.f11) and Preset (.u1p) serialization */
uint32_t  fl_daw_state_max_bytes(void);
uint32_t  fl_daw_state_save_f11(fl_daw_t *ctx, uint8_t *out_buf, uint32_t cap);
int       fl_daw_state_load_f11(fl_daw_t *ctx, const uint8_t *buf, uint32_t len);
uint32_t  fl_daw_preset_save_u1p(fl_daw_t *ctx, const char *name, uint8_t *out_buf, uint32_t cap);
int       fl_daw_preset_load_u1p(fl_daw_t *ctx, const uint8_t *buf, uint32_t len);

/* Framebuffer render hook (240x180, 480x360, or 800x600 RGB565 big-endian) */
#define FL_DAW_FB_MAX_W 800u
#define FL_DAW_FB_MAX_H 600u
#define FL_DAW_PRESET_INIT_SLOT 0xFFFEu
int       fl_daw_render_fb(fl_daw_t *ctx, int width, int height, uint16_t *out_rgb565);

/* Diagnostics */
uint32_t  fl_daw_active_engine(const fl_daw_t *ctx);
uint32_t  fl_daw_active_track(const fl_daw_t *ctx);
uint32_t  fl_daw_engine_count(void);
double    fl_daw_sample_rate(const fl_daw_t *ctx);
uint32_t  fl_daw_mc_workers(void);

/* Touch, Hardware Buttons, Encoders, UI Tick & Catalog/Telemetry (Lote 6 Native GUI) */
enum {
    FL_DAW_TOUCH_DOWN   = 0,
    FL_DAW_TOUCH_MOVE   = 1,
    FL_DAW_TOUCH_UP     = 2,
    FL_DAW_TOUCH_CANCEL = 3
};

enum {
    FL_DAW_BTN_FX    = 0,
    FL_DAW_BTN_SCL   = 1,
    FL_DAW_BTN_ENV   = 2,
    FL_DAW_BTN_LFO   = 3,
    FL_DAW_BTN_EDIT  = 4,
    FL_DAW_BTN_GLO   = 5,
    FL_DAW_BTN_HOME  = 6,
    FL_DAW_BTN_SAVE  = 7,
    FL_DAW_BTN_ARP   = 8,
    FL_DAW_BTN_SEQ   = 9,
    FL_DAW_BTN_PLAY  = 10,
    FL_DAW_BTN_REC   = 11,
    FL_DAW_BTN_OCTDN = 12,
    FL_DAW_BTN_OCTUP = 13,
    FL_DAW_BTN_COUNT = 14
};

enum {
    FL_DAW_ENC_SELECT = 0,
    FL_DAW_ENC_ALGO   = 1,
    FL_DAW_ENC_PRESET = 2,
    FL_DAW_ENC_K1     = 3,
    FL_DAW_ENC_K2     = 4,
    FL_DAW_ENC_K3     = 5,
    FL_DAW_ENC_K4     = 6,
    FL_DAW_ENC_COUNT  = 7
};

enum {
    FL_DAW_NAV_HOME = 0,
    FL_DAW_NAV_EDIT,
    FL_DAW_NAV_FX,
    FL_DAW_NAV_SEQ,
    FL_DAW_NAV_ENV,
    FL_DAW_NAV_LFO,
    FL_DAW_NAV_ARP,
    FL_DAW_NAV_GLO,
    FL_DAW_NAV_SCL,
    FL_DAW_NAV_SAVE,
    FL_DAW_NAV_MENU,
    FL_DAW_NAV_BACK,
    FL_DAW_NAV_PAGE_PREV,
    FL_DAW_NAV_PAGE_NEXT,
    FL_DAW_NAV_UNDO,
    FL_DAW_NAV_HELP
};

typedef struct {
    char     label[12];
    char     value[16];
    int32_t  ratio_1000; /* 0..1000 */
} fl_daw_knob_telem_t;

typedef struct {
    uint32_t active_track;       /* 0..7 */
    uint8_t  track_on_mask;      /* bit i = track i enabled (!part_off(i)) */
    uint8_t  track_mute_mask;    /* bit i = track i muted */
    uint32_t active_engine;      /* 0..NENGINES-1 */
    uint32_t active_preset;
    uint32_t sound_gen;          /* increments on engine/preset/reset change */
    char     engine_name[24];
    char     preset_name[32];
    char     page_title[24];
    uint8_t  is_home;
    uint8_t  is_menu;
    uint8_t  playing;
    uint8_t  recording;
    uint8_t  arp_latch;
    uint8_t  step_rec;
    int8_t   octave;
    int16_t  bpm;
    uint16_t master_adc;
    uint8_t  mod_wheel;          /* 0..127 non-return firmware TSEL->mw */
    uint16_t pitch_bend;         /* 0..16383 (center 8192) */
    uint8_t  active_voices;
    uint8_t  mut_sect;           /* 0..5 (ALL, OSC, FLT, ENV, MOD, FX) */
    uint8_t  mut_wild;           /* 0=SMART, 1=WILD */
    uint8_t  mut_undo_avail;
    int8_t   macros[8];
    float    rms_l;
    float    rms_r;
    float    scope[64];
    fl_daw_knob_telem_t knobs[8];
    /* v5.54 Live Performance Quad & FX/True-Peak telemetry (appended to preserve ABI offsets) */
    uint8_t  perf_cut;
    uint8_t  perf_res;
    uint8_t  bpm_locked;
    uint8_t  ins_has_dispr;
    uint8_t  ins_has_dyneq;
    float    true_peak_db;
    float    dyneq_gr_db;
} fl_daw_telemetry_t;

typedef struct {
    char    label[16];
    char    value_text[20];
    float   norm;       /* 0..1 */
    float   def_norm;   /* 0..1 */
    int32_t min_val;
    int32_t max_val;
    int32_t cur_val;
    uint8_t is_enum;
    uint8_t is_bipolar;
} fl_daw_deck_param_t;

typedef struct {
    uint8_t src;
    uint8_t dst;
    int8_t  amt;
    uint8_t bypass;
    char    src_name[12];
    char    dst_name[12];
} fl_daw_mod_slot_t;

int       fl_daw_touch(fl_daw_t *ctx, int kind, int x, int y);
void      fl_daw_button(fl_daw_t *ctx, int btn_id, int pressed);
void      fl_daw_encoder(fl_daw_t *ctx, int enc_id, int delta);
void      fl_daw_ui_tick(fl_daw_t *ctx, uint32_t dt_ms);

void      fl_daw_select_track(fl_daw_t *ctx, uint32_t trk_idx);
void      fl_daw_select_engine(fl_daw_t *ctx, uint32_t eng_id);
void      fl_daw_select_preset(fl_daw_t *ctx, uint32_t eng_id, uint32_t preset_idx);
void      fl_daw_step_engine(fl_daw_t *ctx, int dir);
void      fl_daw_step_preset(fl_daw_t *ctx, int dir);
void      fl_daw_panic(fl_daw_t *ctx);
void      fl_daw_reset_sound(fl_daw_t *ctx);
void      fl_daw_mutate(fl_daw_t *ctx, int sect, int wild, int undo);
void      fl_daw_set_play_stop(fl_daw_t *ctx, int mode); /* -1=toggle, 0=stop, 1=play */
void      fl_daw_set_rec(fl_daw_t *ctx, int mode);       /* -1=toggle, 0=off, 1=on */
void      fl_daw_set_arp_latch(fl_daw_t *ctx, int mode); /* -1=toggle, 0=off, 1=on */
void      fl_daw_tap_tempo(fl_daw_t *ctx);
void      fl_daw_set_page_nav(fl_daw_t *ctx, int nav_cmd);
void      fl_daw_set_mod_wheel(fl_daw_t *ctx, uint8_t val7);
void      fl_daw_set_pitch_bend(fl_daw_t *ctx, uint16_t pb14);
void      fl_daw_set_octave(fl_daw_t *ctx, int delta);
void      fl_daw_perf_quad_adjust(fl_daw_t *ctx, int knob_idx, int delta); /* 1=BPM, 2=CUTOFF, 3=RESO */

uint32_t  fl_daw_shown_engine_count(void);
uint32_t  fl_daw_shown_engine_id(uint32_t shown_idx);
uint32_t  fl_daw_engine_rank(uint32_t eng_id);
const char *fl_daw_engine_name(uint32_t eng_id);
uint32_t  fl_daw_family_count(void);
const char *fl_daw_family_name(uint32_t fam_idx, int full);
void      fl_daw_family_range(uint32_t fam_idx, uint32_t *out_start, uint32_t *out_count);
uint32_t  fl_daw_preset_count(uint32_t eng_id);
const char *fl_daw_preset_name(uint32_t eng_id, uint32_t preset_idx);
uint32_t  fl_daw_mut_sect_count(void);
const char *fl_daw_mut_sect_name(uint32_t sect);

void      fl_daw_get_telemetry(fl_daw_t *ctx, fl_daw_telemetry_t *out);
uint32_t  fl_daw_deck_param_count(int tab_idx);
int       fl_daw_deck_get_param(fl_daw_t *ctx, int tab_idx, uint32_t slot_idx, fl_daw_deck_param_t *out);
void      fl_daw_deck_set_param(fl_daw_t *ctx, int tab_idx, uint32_t slot_idx, float norm01);
uint32_t  fl_daw_mod_slot_count(void);
int       fl_daw_mod_slot_get(fl_daw_t *ctx, uint32_t slot_idx, fl_daw_mod_slot_t *out);
void      fl_daw_mod_slot_set(fl_daw_t *ctx, uint32_t slot_idx, int src_delta, int dst_delta, int8_t amt, int toggle_bypass);
fl_daw_t *fl_daw_active_singleton(void);

/* User DSP (.wasm) 3-ABI sandbox (Felucca / Heavy hvcc / Faust -lang wasm) */
enum {
    FL_DAW_USERDSP_ABI_NONE    = -1,
    FL_DAW_USERDSP_ABI_FELUCCA = 0,
    FL_DAW_USERDSP_ABI_HVCC    = 1,
    FL_DAW_USERDSP_ABI_FAUST   = 2
};

enum {
    FL_DAW_USERDSP_MODE_SYNTH  = 0,
    FL_DAW_USERDSP_MODE_INSERT = 1
};

enum {
    FL_DAW_USERDSP_CH_ALL    = 0,
    FL_DAW_USERDSP_CH_MPE    = 17,
    FL_DAW_USERDSP_CH_ACTIVE = 18
};

int       fl_daw_userdsp_load(fl_daw_t *ctx, const char *path, char *err, uint32_t err_cap);
int       fl_daw_userdsp_load_bytes(fl_daw_t *ctx, const uint8_t *bytes, uint32_t len,
                                    const char *label, const char *meta_json,
                                    char *err, uint32_t err_cap);
void      fl_daw_userdsp_unload(fl_daw_t *ctx);
int       fl_daw_userdsp_is_loaded(const fl_daw_t *ctx);
int       fl_daw_userdsp_abi(const fl_daw_t *ctx);
void      fl_daw_userdsp_set_param(fl_daw_t *ctx, int idx, float v01);
float     fl_daw_userdsp_get_param(const fl_daw_t *ctx, int idx);
void      fl_daw_userdsp_set_bypass(fl_daw_t *ctx, int bypass);
void      fl_daw_userdsp_set_mode(fl_daw_t *ctx, int mode);
void      fl_daw_userdsp_set_midi_config(fl_daw_t *ctx, int channel_mode, int poly_voices, float dry_wet);
void      fl_daw_userdsp_set_mpe_bend_range(fl_daw_t *ctx, int semis);
void      fl_daw_userdsp_set_param_cc(fl_daw_t *ctx, int idx, int cc);
void      fl_daw_userdsp_midi(fl_daw_t *ctx, uint8_t status, uint8_t d1, uint8_t d2);
int       fl_daw_userdsp_status(const fl_daw_t *ctx, char *json_out, uint32_t cap);

/* Optional 4-channel FOA & 9-channel HOA2 (ACN/SN3D) discrete bus exports. */
void      fl_daw_get_foa_block(const fl_daw_t *ctx, float *w, float *y, float *z, float *x, uint32_t n);
void      fl_daw_get_hoa2_block(const fl_daw_t *ctx, float *ch_out[9], uint32_t n);

/* ODDSound MTS-ESP (0BSD) client microtuning integration. */
int       fl_daw_mts_esp_has_master(const fl_daw_t *ctx);
void      fl_daw_mts_esp_set_test_override(int active, uint8_t note, int32_t c10);
int32_t   fl_daw_mts_esp_get_note_c10(uint8_t note);

#ifdef __cplusplus
}
#endif
