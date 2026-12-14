/* SPDX-License-Identifier: GPL-3.0-only
 * Lote UI-1 / UI-2: Exclusive 800x600 Native Geometry (`fb1`) & Companion Cards.
 * Isolates screen and panel layout coordinates into `ul_lay` for native 800x600 rendering.
 */
#ifndef UL_VIEW_H
#define UL_VIEW_H

#include <stdint.h>

#define UL_NATIVE_W 800u
#define UL_NATIVE_H 600u

#ifndef UL_TOUCH_EVENTS_DEFINED
#define UL_TOUCH_EVENTS_DEFINED 1
enum {
    UL_TOUCH_DOWN   = 0,
    UL_TOUCH_MOVE   = 1,
    UL_TOUCH_UP     = 2,
    UL_TOUCH_CANCEL = 3
};
#endif

enum {
    UL_VIEW_STD    = 0,
    UL_VIEW_DETAIL = 1,
    UL_VIEW_WIDE   = 2
};

typedef struct {
    uint16_t host_w, host_h;
    uint16_t scr_w, scr_h;
    uint16_t head_h, foot_y, foot_h;
    uint16_t card_x, card_y, card_h;
    uint16_t card2_x, card2_y, card2_h;
    uint16_t graph_x, graph_y, graph_w, graph_h;
    uint8_t  view_mode;
    uint8_t  cols_per_row;
    uint8_t  rows_shown;
    uint8_t  comp_page;
} ul_layout_t;

static ul_layout_t ul_lay;
static uint8_t ul_fb1_host;
static uint16_t ul_wide_w, ul_wide_h;

static int      ul_is_hd(void);
static uint16_t ul_head_h(void);
static uint16_t ul_foot_h(void);
static uint16_t ul_foot_y(void);
static uint16_t ul_half_w(void);
static uint16_t ul_body_x(void);
static uint16_t ul_body_y(void);
static uint16_t ul_body_w(void);
static uint16_t ul_body_h(void);
static uint16_t ul_aux_x(void);
static uint16_t ul_aux_w(void);
static uint16_t ul_card_w(void);
static uint16_t ul_card_x(uint32_t c);
static int      ul_view_on(void);
static int      ul_view_wide(void);
static int      ul_view_dense_active(void);
static int      ul_view_full_panel_graph(void);
static int      ul_seq_group(uint32_t g);
static const char *ul_seq_group_tag(uint32_t g);
static int      ul_seq_is_tessera(uint32_t g);
static uint32_t ul_companion_page(uint32_t pg_idx);
static void     ul_lay_sync(void);
static void     ul_view_set(uint32_t on);
static void     ul_view_toggle(void);
static int32_t  ul_fb_resize(int32_t w, int32_t h);

#endif
