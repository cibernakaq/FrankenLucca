/* SPDX-License-Identifier: GPL-3.0-only
 * Pure Native C++ Shared DAW Plugin GUI for FrankenLucca Unleashed
 * (1:1 FrankenLucca Studio WS-only faceplate + 6-Tab Studio Deck + Preset Browser).
 * Zero third-party dependencies: Win32 Direct2D/DirectWrite/WIC or Linux X11/Cairo. */
#pragma once

#include <stddef.h>
#include <stdint.h>

#include "fl_daw_core.h"

#ifdef __cplusplus
extern "C" {
#endif

#define FL_DAW_GUI_CANONICAL_W 1360
#define FL_DAW_GUI_CANONICAL_H 880

typedef struct fl_daw_gui fl_daw_gui_t;

enum {
    FL_DAW_GUI_CTRL_LCD = 0,
    FL_DAW_GUI_CTRL_MOD_WHEEL,
    FL_DAW_GUI_CTRL_PITCH_WHEEL,
    FL_DAW_GUI_CTRL_RST,
    FL_DAW_GUI_CTRL_PRST,
    FL_DAW_GUI_CTRL_DECK,
    FL_DAW_GUI_CTRL_HIDE_KB,
    FL_DAW_GUI_CTRL_T5,
    FL_DAW_GUI_CTRL_PLAY,
    FL_DAW_GUI_CTRL_REC,
    FL_DAW_GUI_CTRL_PANIC,
    FL_DAW_GUI_CTRL_MUTATE,
    FL_DAW_GUI_CTRL_MUT_CFG,
    FL_DAW_GUI_CTRL_HOME,
    FL_DAW_GUI_CTRL_EDIT,
    FL_DAW_GUI_CTRL_FX,
    FL_DAW_GUI_CTRL_SEQ,
    FL_DAW_GUI_CTRL_MENU,
    FL_DAW_GUI_CTRL_BACK,
    FL_DAW_GUI_CTRL_KEYBOARD,
    FL_DAW_GUI_CTRL_PADS,
    FL_DAW_GUI_CTRL_DECK_TAB0,
    FL_DAW_GUI_CTRL_DECK_TAB1,
    FL_DAW_GUI_CTRL_DECK_TAB2,
    FL_DAW_GUI_CTRL_DECK_TAB3,
    FL_DAW_GUI_CTRL_DECK_TAB4,
    FL_DAW_GUI_CTRL_DECK_TAB5,
    FL_DAW_GUI_CTRL_PB_CLOSE,
    FL_DAW_GUI_CTRL_PB_FIRST_PATCH
};

/* Lifecycle & Platform Attachment */
fl_daw_gui_t *fl_daw_gui_create(fl_daw_t *core);
void          fl_daw_gui_destroy(fl_daw_gui_t *gui);
int           fl_daw_gui_attach_win32(fl_daw_gui_t *gui, void *parent_hwnd);
int           fl_daw_gui_attach_x11(fl_daw_gui_t *gui, uintptr_t parent_xid);
void          fl_daw_gui_detach(fl_daw_gui_t *gui);
void          fl_daw_gui_set_size(fl_daw_gui_t *gui, int w, int h);
void          fl_daw_gui_get_preferred_size(const fl_daw_gui_t *gui, int *w, int *h);
void          fl_daw_gui_set_scale(fl_daw_gui_t *gui, double scale);
void          fl_daw_gui_set_visible(fl_daw_gui_t *gui, int visible);
void          fl_daw_gui_tick(fl_daw_gui_t *gui);
void         *fl_daw_gui_native_handle(const fl_daw_gui_t *gui);

/* Host Parameter Notification Hook */
typedef void (*fl_daw_gui_param_cb_t)(void *user, uint32_t param_id, double value);
void          fl_daw_gui_set_param_cb(fl_daw_gui_t *gui, fl_daw_gui_param_cb_t cb, void *user);

/* Programmatic Input & Headless Verification Hooks */
int           fl_daw_gui_mouse_down(fl_daw_gui_t *gui, int x, int y, int button);
int           fl_daw_gui_mouse_move(fl_daw_gui_t *gui, int x, int y);
int           fl_daw_gui_mouse_up(fl_daw_gui_t *gui, int x, int y, int button);
int           fl_daw_gui_mouse_wheel(fl_daw_gui_t *gui, int x, int y, float delta);
int           fl_daw_gui_key(fl_daw_gui_t *gui, int key_code, int down);

void          fl_daw_gui_set_deck_open(fl_daw_gui_t *gui, int open);
int           fl_daw_gui_is_deck_open(const fl_daw_gui_t *gui);
void          fl_daw_gui_set_deck_tab(fl_daw_gui_t *gui, int tab_idx);
int           fl_daw_gui_get_deck_tab(const fl_daw_gui_t *gui);
void          fl_daw_gui_set_preset_browser_open(fl_daw_gui_t *gui, int open);
int           fl_daw_gui_is_preset_browser_open(const fl_daw_gui_t *gui);
void          fl_daw_gui_set_kb_hidden(fl_daw_gui_t *gui, int hidden);
int           fl_daw_gui_is_kb_hidden(const fl_daw_gui_t *gui);
int           fl_daw_gui_get_mod_wheel(const fl_daw_gui_t *gui);
int           fl_daw_gui_get_pitch_bend(const fl_daw_gui_t *gui);
int           fl_daw_gui_get_control_rect(const fl_daw_gui_t *gui, int ctrl_id, int *x, int *y, int *w, int *h);

int           fl_daw_gui_render_png(fl_daw_gui_t *gui, const char *path, int w, int h);

#ifdef __cplusplus
}
#endif
