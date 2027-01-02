/* SPDX-License-Identifier: GPL-3.0-only
 * Linux X11 + Cairo backend for FrankenLucca Studio DAW GUI. */

#ifdef __linux__

#include <X11/Xlib.h>
#include <X11/Xutil.h>
#ifdef None
#  undef None
#endif
#include <cairo/cairo.h>
#include <cairo/cairo-xlib.h>

#include <algorithm>
#include <cmath>
#include <cstring>

#include "fl_daw_gui.h"
#include "fl_daw_gui_shared.hpp"

namespace {

using namespace flgui;

class CairoRenderer final : public IGuiDraw {
public:
    explicit CairoRenderer(cairo_t *cr) : cr_(cr) {}

    void setColor(Color c) {
        cairo_set_source_rgba(cr_, c.r(), c.g(), c.b(), c.a());
    }

    void roundPath(Rect r, float rad) {
        if (rad <= 0.1f) {
            cairo_rectangle(cr_, r.x, r.y, r.w, r.h);
            return;
        }
        float d = std::min(rad, std::min(r.w, r.h) * 0.5f);
        cairo_new_sub_path(cr_);
        cairo_arc(cr_, r.x + r.w - d, r.y + d, d, -M_PI * 0.5, 0.0);
        cairo_arc(cr_, r.x + r.w - d, r.y + r.h - d, d, 0.0, M_PI * 0.5);
        cairo_arc(cr_, r.x + d, r.y + r.h - d, d, M_PI * 0.5, M_PI);
        cairo_arc(cr_, r.x + d, r.y + d, d, M_PI, M_PI * 1.5);
        cairo_close_path(cr_);
    }

    void clear(Color c) override {
        setColor(c);
        cairo_paint(cr_);
    }

    void fillRect(Rect r, Color c, float radius) override {
        setColor(c);
        roundPath(r, radius);
        cairo_fill(cr_);
    }

    void strokeRect(Rect r, Color c, float width, float radius) override {
        setColor(c);
        cairo_set_line_width(cr_, width);
        roundPath(r, radius);
        cairo_stroke(cr_);
    }

    void fillCircle(float cx, float cy, float radius, Color c) override {
        setColor(c);
        cairo_arc(cr_, cx, cy, radius, 0.0, 2.0 * M_PI);
        cairo_fill(cr_);
    }

    void strokeCircle(float cx, float cy, float radius, Color c, float width) override {
        setColor(c);
        cairo_set_line_width(cr_, width);
        cairo_arc(cr_, cx, cy, radius, 0.0, 2.0 * M_PI);
        cairo_stroke(cr_);
    }

    void drawLine(float x0, float y0, float x1, float y1, Color c, float width) override {
        setColor(c);
        cairo_set_line_width(cr_, width);
        cairo_move_to(cr_, x0, y0);
        cairo_line_to(cr_, x1, y1);
        cairo_stroke(cr_);
    }

    void drawArc(float cx, float cy, float radius, float a0_deg, float a1_deg, Color c, float width) override {
        setColor(c);
        cairo_set_line_width(cr_, width);
        cairo_arc(cr_, cx, cy, radius, a0_deg * M_PI / 180.0, a1_deg * M_PI / 180.0);
        cairo_stroke(cr_);
    }

    void drawPolyline(const float *pts_xy, int count, Color c, float width) override {
        if (!pts_xy || count < 2) return;
        setColor(c);
        cairo_set_line_width(cr_, width);
        cairo_move_to(cr_, pts_xy[0], pts_xy[1]);
        for (int i = 1; i < count; ++i)
            cairo_line_to(cr_, pts_xy[i * 2], pts_xy[i * 2 + 1]);
        cairo_stroke(cr_);
    }

    void drawText(Rect r, const char *text, Color c, float size, TextAlign align, bool bold) override {
        if (!text || !text[0]) return;
        setColor(c);
        cairo_select_font_face(cr_, "sans-serif", CAIRO_FONT_SLANT_NORMAL,
                               bold ? CAIRO_FONT_WEIGHT_BOLD : CAIRO_FONT_WEIGHT_NORMAL);
        cairo_set_font_size(cr_, size);
        cairo_text_extents_t ext{};
        cairo_text_extents(cr_, text, &ext);
        double tx = r.x + 2.0;
        if (align == TextAlign::Center)
            tx = r.x + (r.w - ext.width) * 0.5 - ext.x_bearing;
        else if (align == TextAlign::Right)
            tx = r.x + r.w - ext.width - 2.0 - ext.x_bearing;
        double ty = r.y + (r.h + ext.height) * 0.5;
        cairo_save(cr_);
        cairo_rectangle(cr_, r.x, r.y, r.w, r.h);
        cairo_clip(cr_);
        cairo_move_to(cr_, tx, ty);
        cairo_show_text(cr_, text);
        cairo_restore(cr_);
    }

    void drawBitmapBGRA(Rect dst, const uint32_t *bgra, int src_w, int src_h) override {
        if (!bgra || src_w <= 0 || src_h <= 0) return;
        cairo_surface_t *img = cairo_image_surface_create_for_data(
            reinterpret_cast<unsigned char *>(const_cast<uint32_t *>(bgra)),
            CAIRO_FORMAT_ARGB32, src_w, src_h, src_w * 4);
        if (!img) return;
        cairo_save(cr_);
        cairo_translate(cr_, dst.x, dst.y);
        cairo_scale(cr_, dst.w / double(src_w), dst.h / double(src_h));
        cairo_set_source_surface(cr_, img, 0, 0);
        cairo_paint(cr_);
        cairo_restore(cr_);
        cairo_surface_destroy(img);
    }

    void pushClip(Rect r) override {
        cairo_save(cr_);
        cairo_rectangle(cr_, r.x, r.y, r.w, r.h);
        cairo_clip(cr_);
    }

    void popClip() override {
        cairo_restore(cr_);
    }

private:
    cairo_t *cr_{nullptr};
};

} /* namespace */

struct fl_daw_gui {
    flgui::GuiState state;
    Display *dpy{nullptr};
    Window win{0};
    cairo_surface_t *surf{nullptr};
    cairo_t *cr{nullptr};
};

static void x11_redraw(fl_daw_gui_t *g)
{
    if (!g || !g->dpy || !g->win || !g->surf) return;
    if (!g->cr) g->cr = cairo_create(g->surf);
    cairo_save(g->cr);
    cairo_scale(g->cr, double(g->state.win_w) / double(FL_DAW_GUI_CANONICAL_W),
                       double(g->state.win_h) / double(FL_DAW_GUI_CANONICAL_H));
    CairoRenderer r(g->cr);
    g->state.render(r);
    cairo_restore(g->cr);
    cairo_surface_flush(g->surf);
    XFlush(g->dpy);
}

extern "C" {

fl_daw_gui_t *fl_daw_gui_create(fl_daw_t *core)
{
    if (!core) return nullptr;
    fl_daw_gui_t *g = new fl_daw_gui_t();
    g->state.core = core;
    g->state.syncTelemetry();
    return g;
}

void fl_daw_gui_destroy(fl_daw_gui_t *gui)
{
    if (!gui) return;
    fl_daw_gui_detach(gui);
    delete gui;
}

int fl_daw_gui_attach_win32(fl_daw_gui_t *gui, void *parent_hwnd)
{
    (void)gui;
    (void)parent_hwnd;
    return 0;
}

int fl_daw_gui_attach_x11(fl_daw_gui_t *gui, uintptr_t parent_xid)
{
    if (!gui) return 0;
    fl_daw_gui_detach(gui);
    gui->dpy = XOpenDisplay(nullptr);
    if (!gui->dpy) return 0;
    int scr = DefaultScreen(gui->dpy);
    Window parent = parent_xid ? Window(parent_xid) : RootWindow(gui->dpy, scr);
    gui->win = XCreateSimpleWindow(gui->dpy, parent, 0, 0,
                                   unsigned(gui->state.win_w), unsigned(gui->state.win_h),
                                   0, 0, 0x0C0F14u);
    XSelectInput(gui->dpy, gui->win,
                 ExposureMask | StructureNotifyMask | ButtonPressMask | ButtonReleaseMask |
                 PointerMotionMask | KeyPressMask | KeyReleaseMask);
    XMapWindow(gui->dpy, gui->win);
    gui->surf = cairo_xlib_surface_create(gui->dpy, gui->win, DefaultVisual(gui->dpy, scr),
                                          gui->state.win_w, gui->state.win_h);
    x11_redraw(gui);
    return 1;
}

void fl_daw_gui_detach(fl_daw_gui_t *gui)
{
    if (!gui) return;
    if (gui->cr) { cairo_destroy(gui->cr); gui->cr = nullptr; }
    if (gui->surf) { cairo_surface_destroy(gui->surf); gui->surf = nullptr; }
    if (gui->dpy && gui->win) { XDestroyWindow(gui->dpy, gui->win); gui->win = 0; }
    if (gui->dpy) { XCloseDisplay(gui->dpy); gui->dpy = nullptr; }
}

void fl_daw_gui_set_size(fl_daw_gui_t *gui, int w, int h)
{
    if (!gui) return;
    gui->state.win_w = std::clamp(w, 680, 3840);
    gui->state.win_h = std::clamp(h, 440, 2160);
    if (gui->dpy && gui->win)
        XResizeWindow(gui->dpy, gui->win, unsigned(gui->state.win_w), unsigned(gui->state.win_h));
    if (gui->surf)
        cairo_xlib_surface_set_size(gui->surf, gui->state.win_w, gui->state.win_h);
    x11_redraw(gui);
}

void fl_daw_gui_get_preferred_size(const fl_daw_gui_t *gui, int *w, int *h)
{
    double s = gui ? gui->state.scale : 1.0;
    if (s < 0.5) s = 1.0;
    if (w) *w = int(std::lround(double(FL_DAW_GUI_CANONICAL_W) * s));
    if (h) *h = int(std::lround(double(FL_DAW_GUI_CANONICAL_H) * s));
}

void fl_daw_gui_set_scale(fl_daw_gui_t *gui, double scale)
{
    if (gui) gui->state.scale = std::clamp(scale, 0.5, 4.0);
}

void fl_daw_gui_set_visible(fl_daw_gui_t *gui, int visible)
{
    if (!gui) return;
    gui->state.visible = visible ? 1 : 0;
    if (gui->dpy && gui->win) {
        if (visible) XMapWindow(gui->dpy, gui->win);
        else XUnmapWindow(gui->dpy, gui->win);
        XFlush(gui->dpy);
    }
}

void fl_daw_gui_tick(fl_daw_gui_t *gui)
{
    if (!gui || !gui->state.core) return;
    fl_daw_ui_tick(gui->state.core, 33u);
    if (gui->dpy && gui->win) {
        XEvent ev{};
        while (XPending(gui->dpy)) {
            XNextEvent(gui->dpy, &ev);
            if (ev.type == ButtonPress) {
                if (ev.xbutton.button == 4) gui->state.onMouseWheel(ev.xbutton.x, ev.xbutton.y, 1.0f);
                else if (ev.xbutton.button == 5) gui->state.onMouseWheel(ev.xbutton.x, ev.xbutton.y, -1.0f);
                else gui->state.onMouseDown(ev.xbutton.x, ev.xbutton.y, int(ev.xbutton.button));
            } else if (ev.type == MotionNotify) {
                gui->state.onMouseMove(ev.xmotion.x, ev.xmotion.y);
            } else if (ev.type == ButtonRelease) {
                if (ev.xbutton.button != 4 && ev.xbutton.button != 5)
                    gui->state.onMouseUp(ev.xbutton.x, ev.xbutton.y, int(ev.xbutton.button));
            } else if (ev.type == ConfigureNotify) {
                if (ev.xconfigure.width > 0 && ev.xconfigure.height > 0) {
                    gui->state.win_w = ev.xconfigure.width;
                    gui->state.win_h = ev.xconfigure.height;
                }
            } else if (ev.type == KeyPress) {
                KeySym ks = XLookupKeysym(&ev.xkey, 0);
                gui->state.onKey(int(ks), 1);
            } else if (ev.type == KeyRelease) {
                KeySym ks = XLookupKeysym(&ev.xkey, 0);
                gui->state.onKey(int(ks), 0);
            }
        }
        x11_redraw(gui);
    }
}

void *fl_daw_gui_native_handle(const fl_daw_gui_t *gui)
{
    return gui ? reinterpret_cast<void *>(uintptr_t(gui->win)) : nullptr;
}

void fl_daw_gui_set_param_cb(fl_daw_gui_t *gui, fl_daw_gui_param_cb_t cb, void *user)
{
    if (!gui) return;
    gui->state.param_cb = cb;
    gui->state.param_user = user;
}

int fl_daw_gui_mouse_down(fl_daw_gui_t *gui, int x, int y, int button) { return gui ? gui->state.onMouseDown(x, y, button) : 0; }
int fl_daw_gui_mouse_move(fl_daw_gui_t *gui, int x, int y)             { return gui ? gui->state.onMouseMove(x, y) : 0; }
int fl_daw_gui_mouse_up(fl_daw_gui_t *gui, int x, int y, int button)   { return gui ? gui->state.onMouseUp(x, y, button) : 0; }
int fl_daw_gui_mouse_wheel(fl_daw_gui_t *gui, int x, int y, float d)   { return gui ? gui->state.onMouseWheel(x, y, d) : 0; }
int fl_daw_gui_key(fl_daw_gui_t *gui, int key_code, int down)          { return gui ? gui->state.onKey(key_code, down) : 0; }
void fl_daw_gui_set_deck_open(fl_daw_gui_t *gui, int open)             { if (gui) gui->state.deck_open = (open != 0); }
int fl_daw_gui_is_deck_open(const fl_daw_gui_t *gui)                   { return gui && gui->state.deck_open ? 1 : 0; }
void fl_daw_gui_set_deck_tab(fl_daw_gui_t *gui, int tab_idx)           { if (gui) gui->state.deck_tab = std::clamp(tab_idx, 0, 5); }
int fl_daw_gui_get_deck_tab(const fl_daw_gui_t *gui)                   { return gui ? gui->state.deck_tab : 0; }
void fl_daw_gui_set_preset_browser_open(fl_daw_gui_t *gui, int open)   { if (gui) gui->state.preset_open = (open != 0); }
int fl_daw_gui_is_preset_browser_open(const fl_daw_gui_t *gui)         { return gui && gui->state.preset_open ? 1 : 0; }
void fl_daw_gui_set_kb_hidden(fl_daw_gui_t *gui, int hidden)           { if (gui) gui->state.kb_hidden = (hidden != 0); }
int fl_daw_gui_is_kb_hidden(const fl_daw_gui_t *gui)                     { return gui && gui->state.kb_hidden ? 1 : 0; }
int fl_daw_gui_get_mod_wheel(const fl_daw_gui_t *gui)                  { return gui ? int(gui->state.mod_wheel) : 0; }
int fl_daw_gui_get_pitch_bend(const fl_daw_gui_t *gui)                 { return gui ? int(gui->state.pitch_bend) : 8192; }
int fl_daw_gui_get_control_rect(const fl_daw_gui_t *gui, int ctrl_id, int *x, int *y, int *w, int *h) {
    return gui ? gui->state.getControlRect(ctrl_id, x, y, w, h) : 0;
}

int fl_daw_gui_render_png(fl_daw_gui_t *gui, const char *path, int w, int h)
{
    if (!gui || !path || w <= 0 || h <= 0) return 0;
    int pw = gui->state.win_w, ph = gui->state.win_h;
    gui->state.win_w = w; gui->state.win_h = h;
    cairo_surface_t *img = cairo_image_surface_create(CAIRO_FORMAT_ARGB32, w, h);
    cairo_t *cr = cairo_create(img);
    cairo_scale(cr, double(w) / double(FL_DAW_GUI_CANONICAL_W),
                    double(h) / double(FL_DAW_GUI_CANONICAL_H));
    CairoRenderer r(cr);
    gui->state.render(r);
    cairo_status_t st = cairo_surface_write_to_png(img, path);
    cairo_destroy(cr);
    cairo_surface_destroy(img);
    gui->state.win_w = pw; gui->state.win_h = ph;
    return st == CAIRO_STATUS_SUCCESS ? 1 : 0;
}

} /* extern "C" */

#endif /* __linux__ */
