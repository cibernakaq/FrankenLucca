/* SPDX-License-Identifier: GPL-3.0-only
 * Win32 Direct2D + DirectWrite + WIC backend for FrankenLucca Studio DAW GUI.
 * Zero third-party dependencies. */

#ifdef _WIN32

#ifndef WIN32_LEAN_AND_MEAN
#  define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#  define NOMINMAX
#endif

#include <windows.h>
#include <windowsx.h>
#include <d2d1.h>
#include <dwrite.h>
#include <wincodec.h>

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <vector>

#include "fl_daw_gui.h"
#include "fl_daw_gui_shared.hpp"

namespace {

using namespace flgui;

static D2D1_COLOR_F toD2DColor(Color c)
{
    return D2D1::ColorF(c.r(), c.g(), c.b(), c.a());
}

static D2D1_RECT_F toD2DRect(Rect r)
{
    return D2D1::RectF(r.x, r.y, r.x + r.w, r.y + r.h);
}

class D2DRenderer final : public IGuiDraw {
public:
    D2DRenderer(ID2D1Factory *fac, IDWriteFactory *dw, ID2D1RenderTarget *rt,
                IDWriteTextFormat *fmtReg, IDWriteTextFormat *fmtBold)
        : fac_(fac), dw_(dw), rt_(rt), fmtReg_(fmtReg), fmtBold_(fmtBold)
    {
        if (rt_)
            rt_->CreateSolidColorBrush(D2D1::ColorF(1, 1, 1, 1), &brush_);
    }

    ~D2DRenderer() override
    {
        if (lcdBmp_) lcdBmp_->Release();
        if (brush_)  brush_->Release();
    }

    void setTarget(ID2D1RenderTarget *rt)
    {
        if (rt_ == rt) return;
        if (lcdBmp_) { lcdBmp_->Release(); lcdBmp_ = nullptr; }
        if (brush_)  { brush_->Release();  brush_ = nullptr; }
        rt_ = rt;
        if (rt_)
            rt_->CreateSolidColorBrush(D2D1::ColorF(1, 1, 1, 1), &brush_);
    }

    void clear(Color c) override
    {
        if (rt_) rt_->Clear(toD2DColor(c));
    }

    void fillRect(Rect r, Color c, float radius) override
    {
        if (!rt_ || !brush_) return;
        brush_->SetColor(toD2DColor(c));
        if (radius > 0.1f) {
            D2D1_ROUNDED_RECT rr = { toD2DRect(r), radius, radius };
            rt_->FillRoundedRectangle(rr, brush_);
        } else {
            rt_->FillRectangle(toD2DRect(r), brush_);
        }
    }

    void strokeRect(Rect r, Color c, float width, float radius) override
    {
        if (!rt_ || !brush_) return;
        brush_->SetColor(toD2DColor(c));
        if (radius > 0.1f) {
            D2D1_ROUNDED_RECT rr = { toD2DRect(r), radius, radius };
            rt_->DrawRoundedRectangle(rr, brush_, width);
        } else {
            rt_->DrawRectangle(toD2DRect(r), brush_, width);
        }
    }

    void fillCircle(float cx, float cy, float radius, Color c) override
    {
        if (!rt_ || !brush_) return;
        brush_->SetColor(toD2DColor(c));
        rt_->FillEllipse(D2D1::Ellipse(D2D1::Point2F(cx, cy), radius, radius), brush_);
    }

    void strokeCircle(float cx, float cy, float radius, Color c, float width) override
    {
        if (!rt_ || !brush_) return;
        brush_->SetColor(toD2DColor(c));
        rt_->DrawEllipse(D2D1::Ellipse(D2D1::Point2F(cx, cy), radius, radius), brush_, width);
    }

    void drawLine(float x0, float y0, float x1, float y1, Color c, float width) override
    {
        if (!rt_ || !brush_) return;
        brush_->SetColor(toD2DColor(c));
        rt_->DrawLine(D2D1::Point2F(x0, y0), D2D1::Point2F(x1, y1), brush_, width);
    }

    void drawArc(float cx, float cy, float radius, float a0_deg, float a1_deg, Color c, float width) override
    {
        if (!rt_ || !brush_ || !fac_ || std::fabs(a1_deg - a0_deg) < 0.5f) return;
        float r0 = a0_deg * 3.14159265f / 180.0f;
        float r1 = a1_deg * 3.14159265f / 180.0f;
        D2D1_POINT_2F p0 = D2D1::Point2F(cx + std::cos(r0) * radius, cy + std::sin(r0) * radius);
        D2D1_POINT_2F p1 = D2D1::Point2F(cx + std::cos(r1) * radius, cy + std::sin(r1) * radius);
        ID2D1PathGeometry *geo = nullptr;
        if (FAILED(fac_->CreatePathGeometry(&geo)) || !geo) return;
        ID2D1GeometrySink *sink = nullptr;
        if (SUCCEEDED(geo->Open(&sink)) && sink) {
            sink->BeginFigure(p0, D2D1_FIGURE_BEGIN_HOLLOW);
            D2D1_ARC_SEGMENT arc{};
            arc.point = p1;
            arc.size = D2D1::SizeF(radius, radius);
            arc.rotationAngle = 0.0f;
            arc.sweepDirection = (a1_deg >= a0_deg) ? D2D1_SWEEP_DIRECTION_CLOCKWISE : D2D1_SWEEP_DIRECTION_COUNTER_CLOCKWISE;
            arc.arcSize = (std::fabs(a1_deg - a0_deg) > 180.0f) ? D2D1_ARC_SIZE_LARGE : D2D1_ARC_SIZE_SMALL;
            sink->AddArc(arc);
            sink->EndFigure(D2D1_FIGURE_END_OPEN);
            sink->Close();
            sink->Release();
            brush_->SetColor(toD2DColor(c));
            rt_->DrawGeometry(geo, brush_, width);
        }
        geo->Release();
    }

    void drawPolyline(const float *pts_xy, int count, Color c, float width) override
    {
        if (!rt_ || !brush_ || !fac_ || !pts_xy || count < 2) return;
        ID2D1PathGeometry *geo = nullptr;
        if (FAILED(fac_->CreatePathGeometry(&geo)) || !geo) return;
        ID2D1GeometrySink *sink = nullptr;
        if (SUCCEEDED(geo->Open(&sink)) && sink) {
            sink->BeginFigure(D2D1::Point2F(pts_xy[0], pts_xy[1]), D2D1_FIGURE_BEGIN_HOLLOW);
            for (int i = 1; i < count; ++i)
                sink->AddLine(D2D1::Point2F(pts_xy[i * 2], pts_xy[i * 2 + 1]));
            sink->EndFigure(D2D1_FIGURE_END_OPEN);
            sink->Close();
            sink->Release();
            brush_->SetColor(toD2DColor(c));
            rt_->DrawGeometry(geo, brush_, width);
        }
        geo->Release();
    }

    void drawText(Rect r, const char *text, Color c, float size, TextAlign align, bool bold) override
    {
        if (!rt_ || !brush_ || !dw_ || !text || !text[0]) return;
        wchar_t wbuf[256];
        int n = MultiByteToWideChar(CP_UTF8, 0, text, -1, wbuf, 255);
        if (n <= 1) return;
        wbuf[255] = L'\0';

        IDWriteTextFormat *baseFmt = bold ? fmtBold_ : fmtReg_;
        if (!baseFmt) return;
        IDWriteTextLayout *layout = nullptr;
        if (FAILED(dw_->CreateTextLayout(wbuf, UINT32(n - 1), baseFmt, std::max(1.0f, r.w), std::max(1.0f, r.h), &layout)) || !layout)
            return;

        DWRITE_TEXT_RANGE range{0, UINT32(n - 1)};
        layout->SetFontSize(size, range);
        layout->SetTextAlignment(align == TextAlign::Center ? DWRITE_TEXT_ALIGNMENT_CENTER
                                 : (align == TextAlign::Right ? DWRITE_TEXT_ALIGNMENT_TRAILING : DWRITE_TEXT_ALIGNMENT_LEADING));
        layout->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
        layout->SetWordWrapping(DWRITE_WORD_WRAPPING_NO_WRAP);

        DWRITE_TRIMMING trim{DWRITE_TRIMMING_GRANULARITY_CHARACTER, 0, 0};
        IDWriteInlineObject *ellipsis = nullptr;
        if (SUCCEEDED(dw_->CreateEllipsisTrimmingSign(layout, &ellipsis)) && ellipsis) {
            layout->SetTrimming(&trim, ellipsis);
            ellipsis->Release();
        }

        brush_->SetColor(toD2DColor(c));
        rt_->DrawTextLayout(D2D1::Point2F(r.x, r.y), layout, brush_, D2D1_DRAW_TEXT_OPTIONS_CLIP);
        layout->Release();
    }

    void drawBitmapBGRA(Rect dst, const uint32_t *bgra, int src_w, int src_h) override
    {
        if (!rt_ || !bgra || src_w <= 0 || src_h <= 0) return;
        if (!lcdBmp_ || bmpW_ != src_w || bmpH_ != src_h) {
            if (lcdBmp_) { lcdBmp_->Release(); lcdBmp_ = nullptr; }
            D2D1_BITMAP_PROPERTIES props = D2D1::BitmapProperties(
                D2D1::PixelFormat(DXGI_FORMAT_B8G8R8A8_UNORM, D2D1_ALPHA_MODE_IGNORE));
            if (FAILED(rt_->CreateBitmap(D2D1::SizeU(UINT32(src_w), UINT32(src_h)), bgra, UINT32(src_w * 4), props, &lcdBmp_)))
                return;
            bmpW_ = src_w;
            bmpH_ = src_h;
        } else {
            D2D1_RECT_U u = D2D1::RectU(0, 0, UINT32(src_w), UINT32(src_h));
            lcdBmp_->CopyFromMemory(&u, bgra, UINT32(src_w * 4));
        }
        rt_->DrawBitmap(lcdBmp_, toD2DRect(dst), 1.0f, D2D1_BITMAP_INTERPOLATION_MODE_LINEAR);
    }

    void pushClip(Rect r) override
    {
        if (rt_) rt_->PushAxisAlignedClip(toD2DRect(r), D2D1_ANTIALIAS_MODE_PER_PRIMITIVE);
    }

    void popClip() override
    {
        if (rt_) rt_->PopAxisAlignedClip();
    }

private:
    ID2D1Factory *fac_{nullptr};
    IDWriteFactory *dw_{nullptr};
    ID2D1RenderTarget *rt_{nullptr};
    IDWriteTextFormat *fmtReg_{nullptr};
    IDWriteTextFormat *fmtBold_{nullptr};
    ID2D1SolidColorBrush *brush_{nullptr};
    ID2D1Bitmap *lcdBmp_{nullptr};
    int bmpW_{0}, bmpH_{0};
};

} /* namespace */

struct fl_daw_gui {
    flgui::GuiState state;
    HWND hwnd{nullptr};
    HWND parent{nullptr};
    bool com_inited{false};
    ID2D1Factory *d2d_fac{nullptr};
    IDWriteFactory *dw_fac{nullptr};
    IWICImagingFactory *wic_fac{nullptr};
    IDWriteTextFormat *fmt_reg{nullptr};
    IDWriteTextFormat *fmt_bold{nullptr};
    ID2D1HwndRenderTarget *hwnd_rt{nullptr};
    D2DRenderer *renderer{nullptr};
    UINT_PTR timer_id{0};
};

static void gui_paint_hwnd(fl_daw_gui_t *g)
{
    if (!g || !g->hwnd) return;
    PAINTSTRUCT ps{};
    HDC hdc = BeginPaint(g->hwnd, &ps);

    RECT rc{};
    GetClientRect(g->hwnd, &rc);
    int cw = std::max(1, int(rc.right - rc.left));
    int ch = std::max(1, int(rc.bottom - rc.top));
    g->state.win_w = cw;
    g->state.win_h = ch;

    if (g->d2d_fac && !g->hwnd_rt) {
        D2D1_RENDER_TARGET_PROPERTIES props = D2D1::RenderTargetProperties();
        props.dpiX = 96.0f;
        props.dpiY = 96.0f;
        D2D1_HWND_RENDER_TARGET_PROPERTIES hprops =
            D2D1::HwndRenderTargetProperties(g->hwnd, D2D1::SizeU(UINT32(cw), UINT32(ch)));
        if (SUCCEEDED(g->d2d_fac->CreateHwndRenderTarget(props, hprops, &g->hwnd_rt)) && g->hwnd_rt) {
            g->hwnd_rt->SetDpi(96.0f, 96.0f);
            if (!g->renderer)
                g->renderer = new D2DRenderer(g->d2d_fac, g->dw_fac, g->hwnd_rt, g->fmt_reg, g->fmt_bold);
            else
                g->renderer->setTarget(g->hwnd_rt);
        }
    }

    if (g->hwnd_rt && g->renderer) {
        D2D1_SIZE_U curSz = g->hwnd_rt->GetPixelSize();
        if (curSz.width != UINT32(cw) || curSz.height != UINT32(ch))
            g->hwnd_rt->Resize(D2D1::SizeU(UINT32(cw), UINT32(ch)));
        g->hwnd_rt->BeginDraw();
        float sx = float(cw) / float(FL_DAW_GUI_CANONICAL_W);
        float sy = float(ch) / float(FL_DAW_GUI_CANONICAL_H);
        g->hwnd_rt->SetTransform(D2D1::Matrix3x2F::Scale(sx, sy));
        g->state.render(*g->renderer);
        g->hwnd_rt->SetTransform(D2D1::Matrix3x2F::Identity());
        HRESULT hr = g->hwnd_rt->EndDraw();
        if (hr == D2DERR_RECREATE_TARGET) {
            g->renderer->setTarget(nullptr);
            g->hwnd_rt->Release();
            g->hwnd_rt = nullptr;
        }
    } else if (hdc) {
        /* Clean GDI DIB fallback: blit live 800x600 firmware framebuffer */
        g->state.updateLcdBitmap();
        RECT bg{0, 0, cw, ch};
        HBRUSH br = CreateSolidBrush(RGB(14, 17, 22));
        FillRect(hdc, &bg, br);
        DeleteObject(br);
        BITMAPINFO bmi{};
        bmi.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
        bmi.bmiHeader.biWidth = 800;
        bmi.bmiHeader.biHeight = -600;
        bmi.bmiHeader.biPlanes = 1;
        bmi.bmiHeader.biBitCount = 32;
        bmi.bmiHeader.biCompression = BI_RGB;
        int dw = std::min(cw - 40, (ch - 40) * 4 / 3);
        int dh = dw * 3 / 4;
        SetStretchBltMode(hdc, HALFTONE);
        StretchDIBits(hdc, (cw - dw) / 2, (ch - dh) / 2, dw, dh,
                      0, 0, 800, 600, g->state.fb_bgra, &bmi, DIB_RGB_COLORS, SRCCOPY);
    }

    EndPaint(g->hwnd, &ps);
}

static LRESULT CALLBACK gui_wnd_proc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp)
{
    fl_daw_gui_t *g = reinterpret_cast<fl_daw_gui_t *>(GetWindowLongPtrW(hwnd, GWLP_USERDATA));
    switch (msg) {
    case WM_ERASEBKGND:
        return 1;
    case WM_PAINT:
        gui_paint_hwnd(g);
        return 0;
    case WM_SIZE:
        if (g) {
            g->state.win_w = std::max(1, int(LOWORD(lp)));
            g->state.win_h = std::max(1, int(HIWORD(lp)));
            if (g->hwnd_rt)
                g->hwnd_rt->Resize(D2D1::SizeU(UINT32(g->state.win_w), UINT32(g->state.win_h)));
            InvalidateRect(hwnd, nullptr, FALSE);
        }
        return 0;
    case WM_TIMER:
        if (g) {
            fl_daw_gui_tick(g);
            InvalidateRect(hwnd, nullptr, FALSE);
        }
        return 0;
    case WM_LBUTTONDOWN:
        if (g) {
            SetFocus(hwnd);
            SetCapture(hwnd);
            g->state.onMouseDown(GET_X_LPARAM(lp), GET_Y_LPARAM(lp), 0);
            InvalidateRect(hwnd, nullptr, FALSE);
        }
        return 0;
    case WM_MOUSEMOVE:
        if (g) {
            if (g->state.onMouseMove(GET_X_LPARAM(lp), GET_Y_LPARAM(lp)))
                InvalidateRect(hwnd, nullptr, FALSE);
        }
        return 0;
    case WM_LBUTTONUP:
        if (g) {
            ReleaseCapture();
            g->state.onMouseUp(GET_X_LPARAM(lp), GET_Y_LPARAM(lp), 0);
            InvalidateRect(hwnd, nullptr, FALSE);
        }
        return 0;
    case WM_MOUSEWHEEL:
        if (g) {
            POINT pt{GET_X_LPARAM(lp), GET_Y_LPARAM(lp)};
            ScreenToClient(hwnd, &pt);
            float d = float(GET_WHEEL_DELTA_WPARAM(wp)) / float(WHEEL_DELTA);
            if (g->state.onMouseWheel(pt.x, pt.y, d))
                InvalidateRect(hwnd, nullptr, FALSE);
        }
        return 0;
    case WM_KEYDOWN:
        if (g && !(lp & (1 << 30))) {
            if (g->state.onKey(int(wp), 1))
                InvalidateRect(hwnd, nullptr, FALSE);
        }
        return 0;
    case WM_KEYUP:
        if (g) {
            if (g->state.onKey(int(wp), 0))
                InvalidateRect(hwnd, nullptr, FALSE);
        }
        return 0;
    case WM_CAPTURECHANGED:
        if (g && reinterpret_cast<HWND>(lp) != hwnd) {
            g->state.onMouseUp(0, 0, 0);
            InvalidateRect(hwnd, nullptr, FALSE);
        }
        return 0;
    case WM_NCDESTROY:
        if (g) {
            if (g->timer_id) {
                KillTimer(hwnd, g->timer_id);
                g->timer_id = 0;
            }
            if (g->renderer) g->renderer->setTarget(nullptr);
            if (g->hwnd_rt) {
                g->hwnd_rt->Release();
                g->hwnd_rt = nullptr;
            }
            g->hwnd = nullptr;
            SetWindowLongPtrW(hwnd, GWLP_USERDATA, 0);
        }
        return DefWindowProcW(hwnd, msg, wp, lp);
    default:
        return DefWindowProcW(hwnd, msg, wp, lp);
    }
}

static HMODULE gui_dll_hmodule()
{
    HMODULE hmod = nullptr;
    GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
                       reinterpret_cast<LPCWSTR>(&gui_wnd_proc), &hmod);
    return hmod ? hmod : GetModuleHandleW(nullptr);
}

static void gui_register_class()
{
    static bool registered = false;
    if (registered) return;
    WNDCLASSEXW wc{};
    wc.cbSize = sizeof(wc);
    wc.style = CS_HREDRAW | CS_VREDRAW | CS_DBLCLKS;
    wc.lpfnWndProc = gui_wnd_proc;
    wc.hInstance = gui_dll_hmodule();
    wc.hCursor = LoadCursorW(nullptr, MAKEINTRESOURCEW(32512));
    wc.lpszClassName = L"FrankenLuccaDawGuiWnd";
    RegisterClassExW(&wc);
    registered = true;
}

extern "C" {

fl_daw_gui_t *fl_daw_gui_create(fl_daw_t *core)
{
    if (!core) return nullptr;
    fl_daw_gui_t *g = new fl_daw_gui_t();
    g->state.core = core;

    HRESULT hrCom = CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
    g->com_inited = (hrCom == S_OK || hrCom == S_FALSE);

    D2D1CreateFactory(D2D1_FACTORY_TYPE_SINGLE_THREADED, __uuidof(ID2D1Factory), nullptr,
                      reinterpret_cast<void **>(&g->d2d_fac));
    DWriteCreateFactory(DWRITE_FACTORY_TYPE_SHARED, __uuidof(IDWriteFactory),
                        reinterpret_cast<IUnknown **>(&g->dw_fac));
    CoCreateInstance(CLSID_WICImagingFactory, nullptr, CLSCTX_INPROC_SERVER,
                     __uuidof(IWICImagingFactory), reinterpret_cast<void **>(&g->wic_fac));

    if (g->dw_fac) {
        g->dw_fac->CreateTextFormat(L"Segoe UI", nullptr, DWRITE_FONT_WEIGHT_REGULAR,
                                    DWRITE_FONT_STYLE_NORMAL, DWRITE_FONT_STRETCH_NORMAL, 12.0f, L"en-us", &g->fmt_reg);
        g->dw_fac->CreateTextFormat(L"Segoe UI", nullptr, DWRITE_FONT_WEIGHT_SEMI_BOLD,
                                    DWRITE_FONT_STYLE_NORMAL, DWRITE_FONT_STRETCH_NORMAL, 12.0f, L"en-us", &g->fmt_bold);
    }
    g->state.syncTelemetry();
    return g;
}

void fl_daw_gui_destroy(fl_daw_gui_t *gui)
{
    if (!gui) return;
    fl_daw_gui_detach(gui);
    delete gui->renderer;
    gui->renderer = nullptr;
    if (gui->fmt_reg)  gui->fmt_reg->Release();
    if (gui->fmt_bold) gui->fmt_bold->Release();
    if (gui->wic_fac)  gui->wic_fac->Release();
    if (gui->dw_fac)   gui->dw_fac->Release();
    if (gui->d2d_fac)  gui->d2d_fac->Release();
    if (gui->com_inited) CoUninitialize();
    delete gui;
}

int fl_daw_gui_attach_win32(fl_daw_gui_t *gui, void *parent_hwnd)
{
    if (!gui) return 0;
    fl_daw_gui_detach(gui);
    gui_register_class();

    HWND parent = reinterpret_cast<HWND>(parent_hwnd);
    gui->parent = parent;
    DWORD style = parent ? (WS_CHILD | WS_VISIBLE | WS_CLIPCHILDREN) : (WS_OVERLAPPEDWINDOW | WS_VISIBLE);
    gui->hwnd = CreateWindowExW(
        0, L"FrankenLuccaDawGuiWnd", L"FrankenLucca Studio", style,
        0, 0, gui->state.win_w, gui->state.win_h,
        parent, nullptr, gui_dll_hmodule(), nullptr);
    if (!gui->hwnd) return 0;
    SetWindowLongPtrW(gui->hwnd, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(gui));
    gui->timer_id = SetTimer(gui->hwnd, 1, 33, nullptr);
    InvalidateRect(gui->hwnd, nullptr, FALSE);
    return 1;
}

int fl_daw_gui_attach_x11(fl_daw_gui_t *gui, uintptr_t parent_xid)
{
    (void)gui;
    (void)parent_xid;
    return 0;
}

void fl_daw_gui_detach(fl_daw_gui_t *gui)
{
    if (!gui) return;
    if (gui->timer_id && gui->hwnd) {
        KillTimer(gui->hwnd, gui->timer_id);
        gui->timer_id = 0;
    }
    if (gui->renderer) gui->renderer->setTarget(nullptr);
    if (gui->hwnd_rt) {
        gui->hwnd_rt->Release();
        gui->hwnd_rt = nullptr;
    }
    if (gui->hwnd) {
        DestroyWindow(gui->hwnd);
        gui->hwnd = nullptr;
    }
    gui->parent = nullptr;
}

void fl_daw_gui_set_size(fl_daw_gui_t *gui, int w, int h)
{
    if (!gui) return;
    gui->state.win_w = std::clamp(w, 680, 3840);
    gui->state.win_h = std::clamp(h, 440, 2160);
    if (gui->hwnd) {
        SetWindowPos(gui->hwnd, nullptr, 0, 0, gui->state.win_w, gui->state.win_h,
                     SWP_NOMOVE | SWP_NOZORDER | SWP_NOACTIVATE);
        InvalidateRect(gui->hwnd, nullptr, FALSE);
    }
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
    if (!gui) return;
    gui->state.scale = std::clamp(scale, 0.5, 4.0);
}

void fl_daw_gui_set_visible(fl_daw_gui_t *gui, int visible)
{
    if (!gui) return;
    gui->state.visible = visible ? 1 : 0;
    if (gui->hwnd)
        ShowWindow(gui->hwnd, visible ? SW_SHOW : SW_HIDE);
}

void fl_daw_gui_tick(fl_daw_gui_t *gui)
{
    if (!gui || !gui->state.core) return;
    fl_daw_ui_tick(gui->state.core, 33u);
    gui->state.syncTelemetry();
    if (gui->hwnd)
        InvalidateRect(gui->hwnd, nullptr, FALSE);
}

void *fl_daw_gui_native_handle(const fl_daw_gui_t *gui)
{
    return gui ? reinterpret_cast<void *>(gui->hwnd) : nullptr;
}

void fl_daw_gui_set_param_cb(fl_daw_gui_t *gui, fl_daw_gui_param_cb_t cb, void *user)
{
    if (!gui) return;
    gui->state.param_cb = cb;
    gui->state.param_user = user;
}

int fl_daw_gui_mouse_down(fl_daw_gui_t *gui, int x, int y, int button)
{
    return gui ? gui->state.onMouseDown(x, y, button) : 0;
}

int fl_daw_gui_mouse_move(fl_daw_gui_t *gui, int x, int y)
{
    return gui ? gui->state.onMouseMove(x, y) : 0;
}

int fl_daw_gui_mouse_up(fl_daw_gui_t *gui, int x, int y, int button)
{
    return gui ? gui->state.onMouseUp(x, y, button) : 0;
}

int fl_daw_gui_mouse_wheel(fl_daw_gui_t *gui, int x, int y, float delta)
{
    return gui ? gui->state.onMouseWheel(x, y, delta) : 0;
}

int fl_daw_gui_key(fl_daw_gui_t *gui, int key_code, int down)
{
    return gui ? gui->state.onKey(key_code, down) : 0;
}

void fl_daw_gui_set_deck_open(fl_daw_gui_t *gui, int open)
{
    if (gui) gui->state.deck_open = (open != 0);
}

int fl_daw_gui_is_deck_open(const fl_daw_gui_t *gui)
{
    return gui && gui->state.deck_open ? 1 : 0;
}

void fl_daw_gui_set_deck_tab(fl_daw_gui_t *gui, int tab_idx)
{
    if (gui) gui->state.deck_tab = std::clamp(tab_idx, 0, 5);
}

int fl_daw_gui_get_deck_tab(const fl_daw_gui_t *gui)
{
    return gui ? gui->state.deck_tab : 0;
}

void fl_daw_gui_set_preset_browser_open(fl_daw_gui_t *gui, int open)
{
    if (gui) {
        gui->state.preset_open = (open != 0);
        if (open) gui->state.pb_engine = gui->state.telem.active_engine;
    }
}

int fl_daw_gui_is_preset_browser_open(const fl_daw_gui_t *gui)
{
    return gui && gui->state.preset_open ? 1 : 0;
}

void fl_daw_gui_set_kb_hidden(fl_daw_gui_t *gui, int hidden)
{
    if (gui) gui->state.kb_hidden = (hidden != 0);
}

int fl_daw_gui_is_kb_hidden(const fl_daw_gui_t *gui)
{
    return gui && gui->state.kb_hidden ? 1 : 0;
}

int fl_daw_gui_get_mod_wheel(const fl_daw_gui_t *gui)
{
    return gui ? int(gui->state.mod_wheel) : 0;
}

int fl_daw_gui_get_pitch_bend(const fl_daw_gui_t *gui)
{
    return gui ? int(gui->state.pitch_bend) : 8192;
}

int fl_daw_gui_get_control_rect(const fl_daw_gui_t *gui, int ctrl_id, int *x, int *y, int *w, int *h)
{
    return gui ? gui->state.getControlRect(ctrl_id, x, y, w, h) : 0;
}

int fl_daw_gui_render_png(fl_daw_gui_t *gui, const char *path, int w, int h)
{
    if (!gui || !path || !gui->d2d_fac || !gui->wic_fac || w <= 0 || h <= 0)
        return 0;

    int prev_w = gui->state.win_w;
    int prev_h = gui->state.win_h;
    gui->state.win_w = w;
    gui->state.win_h = h;

    IWICBitmap *wicBmp = nullptr;
    HRESULT hr = gui->wic_fac->CreateBitmap(UINT(w), UINT(h), GUID_WICPixelFormat32bppPBGRA,
                                            WICBitmapCacheOnLoad, &wicBmp);
    if (FAILED(hr) || !wicBmp) {
        gui->state.win_w = prev_w;
        gui->state.win_h = prev_h;
        return 0;
    }

    D2D1_RENDER_TARGET_PROPERTIES rtProps = D2D1::RenderTargetProperties(
        D2D1_RENDER_TARGET_TYPE_SOFTWARE,
        D2D1::PixelFormat(DXGI_FORMAT_B8G8R8A8_UNORM, D2D1_ALPHA_MODE_PREMULTIPLIED));
    ID2D1RenderTarget *wicRT = nullptr;
    hr = gui->d2d_fac->CreateWicBitmapRenderTarget(wicBmp, &rtProps, &wicRT);
    if (FAILED(hr) || !wicRT) {
        wicBmp->Release();
        gui->state.win_w = prev_w;
        gui->state.win_h = prev_h;
        return 0;
    }

    {
        D2DRenderer offscreen(gui->d2d_fac, gui->dw_fac, wicRT, gui->fmt_reg, gui->fmt_bold);
        wicRT->BeginDraw();
        float sx = float(w) / float(FL_DAW_GUI_CANONICAL_W);
        float sy = float(h) / float(FL_DAW_GUI_CANONICAL_H);
        wicRT->SetTransform(D2D1::Matrix3x2F::Scale(sx, sy));
        gui->state.render(offscreen);
        wicRT->SetTransform(D2D1::Matrix3x2F::Identity());
        hr = wicRT->EndDraw();
    }
    wicRT->Release();

    int ok = 0;
    if (SUCCEEDED(hr)) {
        wchar_t wpath[MAX_PATH];
        if (MultiByteToWideChar(CP_UTF8, 0, path, -1, wpath, MAX_PATH) > 0) {
            IWICStream *stream = nullptr;
            if (SUCCEEDED(gui->wic_fac->CreateStream(&stream)) && stream) {
                if (SUCCEEDED(stream->InitializeFromFilename(wpath, GENERIC_WRITE))) {
                    IWICBitmapEncoder *enc = nullptr;
                    if (SUCCEEDED(gui->wic_fac->CreateEncoder(GUID_ContainerFormatPng, nullptr, &enc)) && enc) {
                        if (SUCCEEDED(enc->Initialize(stream, WICBitmapEncoderNoCache))) {
                            IWICBitmapFrameEncode *frame = nullptr;
                            if (SUCCEEDED(enc->CreateNewFrame(&frame, nullptr)) && frame) {
                                if (SUCCEEDED(frame->Initialize(nullptr)) &&
                                    SUCCEEDED(frame->SetSize(UINT(w), UINT(h)))) {
                                    WICPixelFormatGUID fmt = GUID_WICPixelFormat32bppBGRA;
                                    frame->SetPixelFormat(&fmt);
                                    if (SUCCEEDED(frame->WriteSource(wicBmp, nullptr)) &&
                                        SUCCEEDED(frame->Commit()) &&
                                        SUCCEEDED(enc->Commit())) {
                                        ok = 1;
                                    }
                                }
                                frame->Release();
                            }
                        }
                        enc->Release();
                    }
                }
                stream->Release();
            }
        }
    }

    wicBmp->Release();
    gui->state.win_w = prev_w;
    gui->state.win_h = prev_h;
    return ok;
}

} /* extern "C" */

#endif /* _WIN32 */
