/* SPDX-License-Identifier: GPL-3.0-only
 * Platform-independent 1:1 FrankenLucca Studio (WS-only) GUI layout,
 * interaction, 6-Tab Studio Deck, Preset Browser, and vector rendering engine. */
#pragma once

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <vector>

#include "fl_daw_gui.h"

namespace flgui {

struct Rect {
    float x{0}, y{0}, w{0}, h{0};
    bool contains(float px, float py) const {
        return px >= x && px < x + w && py >= y && py < y + h;
    }
};

struct Color {
    uint32_t argb{0xFF000000u};
    constexpr Color() = default;
    constexpr explicit Color(uint32_t c) : argb(c) {}
    float r() const { return float((argb >> 16) & 0xFFu) / 255.0f; }
    float g() const { return float((argb >> 8) & 0xFFu) / 255.0f; }
    float b() const { return float(argb & 0xFFu) / 255.0f; }
    float a() const { return float((argb >> 24) & 0xFFu) / 255.0f; }
};

enum class TextAlign { Left, Center, Right };

class IGuiDraw {
public:
    virtual ~IGuiDraw() = default;
    virtual void clear(Color c) = 0;
    virtual void fillRect(Rect r, Color c, float radius = 0.0f) = 0;
    virtual void strokeRect(Rect r, Color c, float width = 1.0f, float radius = 0.0f) = 0;
    virtual void fillCircle(float cx, float cy, float radius, Color c) = 0;
    virtual void strokeCircle(float cx, float cy, float radius, Color c, float width = 1.0f) = 0;
    virtual void drawLine(float x0, float y0, float x1, float y1, Color c, float width = 1.0f) = 0;
    virtual void drawArc(float cx, float cy, float radius, float a0_deg, float a1_deg, Color c, float width = 2.0f) = 0;
    virtual void drawPolyline(const float *pts_xy, int count, Color c, float width = 1.5f) = 0;
    virtual void drawText(Rect r, const char *text, Color c, float size, TextAlign align = TextAlign::Left, bool bold = false) = 0;
    virtual void drawBitmapBGRA(Rect dst, const uint32_t *bgra, int src_w, int src_h) = 0;
    virtual void pushClip(Rect r) = 0;
    virtual void popClip() = 0;
};

namespace pal {
    constexpr Color BG_CHASSIS   {0xFF0C0F14u};
    constexpr Color BG_RAIL      {0xFF131720u};
    constexpr Color BG_CARD      {0xFF191F2Bu};
    constexpr Color BG_BTN       {0xFF202735u};
    constexpr Color BG_BTN_HOVER {0xFF283142u};
    constexpr Color BG_SLOT      {0xFF0E1219u};
    constexpr Color BG_OVERLAY   {0xEE10141Cu};
    constexpr Color BORDER       {0xFF2C3646u};
    constexpr Color BORDER_SOFT  {0xFF222A37u};
    constexpr Color CYAN         {0xFF2ED9FFu};
    constexpr Color CYAN_DIM     {0xFF194B5Bu};
    constexpr Color AMBER        {0xFFFF8833u};
    constexpr Color AMBER_DIM    {0xFF5D351Bu};
    constexpr Color GREEN        {0xFF2FE87Au};
    constexpr Color RED          {0xFFFF4D5Au};
    constexpr Color RED_DIM      {0xFF4D1E26u};
    constexpr Color VIOLET       {0xFFA855F7u};
    constexpr Color TXT_PRI      {0xFFE8EEF5u};
    constexpr Color TXT_SEC      {0xFF94A3B8u};
    constexpr Color TXT_DIM      {0xFF607087u};
    constexpr Color KEY_WHITE    {0xFFF4EDE3u};
    constexpr Color KEY_WHITE_DN {0xFF7DE8FFu};
    constexpr Color KEY_BLACK    {0xFF151820u};
    constexpr Color KEY_BLACK_DN {0xFF2ED9FFu};
}

enum class DragKind {
    None = 0,
    RailEnc,
    StripEnc,
    PitchWheel,
    ModWheel,
    DeckKnob,
    DeckStripKnob,
    DeckCoreEnc,
    DeckFader,
    Keyboard,
    LcdTouch,
    DeckLcdTouch
};

struct GuiState {
    fl_daw_t *core{nullptr};
    int win_w{FL_DAW_GUI_CANONICAL_W};
    int win_h{FL_DAW_GUI_CANONICAL_H};
    double scale{1.0};
    int visible{1};

    bool deck_open{false};
    int  deck_tab{0}; /* 0..5 */
    bool deck_lcd_sync{true};
    int  deck_strip_mode{0}; /* 0=CONTEXT, 1=PARAM 8, 2=MACROS */
    bool preset_open{false};
    bool kb_hidden{false};
    bool macro_strip_mode{false}; /* false = PARAM 8, true = MACROS 1-8 */
    bool mut_cfg_open{false};
    int  pad_mode{0}; /* 0=TRIG, 1=CHORD, 2=SCENE, 3=FX */
    int  kb_hold{0};
    int  active_pad{-1};
    int  active_key{-1};

    /* Cached firmware telemetry & sound generation for Mod Wheel reset tracking */
    fl_daw_telemetry_t telem{};
    uint32_t last_sound_gen{0};
    uint8_t  mod_wheel{0};
    uint16_t pitch_bend{8192};

    /* Preset browser navigation */
    int pb_family{0}; /* 0 = ALL, 1..8 = family+1 */
    uint32_t pb_engine{0};
    int pb_eng_scroll{0};
    int pb_prst_scroll{0};

    /* Drag state */
    DragKind drag_kind{DragKind::None};
    int drag_index{0};
    float drag_start_y{0.0f};
    float drag_start_val{0.0f};
    float hover_x{-1.0f};
    float hover_y{-1.0f};
    uint32_t anim_tick{0};

    /* Callback */
    fl_daw_gui_param_cb_t param_cb{nullptr};
    void *param_user{nullptr};

    /* RGB565BE + BGRA framebuffer cache */
    uint16_t fb_rgb565[800 * 600]{};
    uint32_t fb_bgra[800 * 600]{};

    /* 27-key layout cache (F3..G5) */
    struct KeyRect { Rect r; int key_idx; bool is_black; uint8_t midi_offset; };
    std::vector<KeyRect> keys;

    GuiState() {
        buildKeyMap();
    }

    void buildKeyMap() {
        keys.clear();
        /* F3..G5 = 27 semitones: 16 white keys, 11 black keys */
        static const bool IS_BLACK[27] = {
            false, true, false, true, false, true, false, /* F3 F#3 G3 G#3 A3 A#3 B3 */
            false, true, false, true, false,              /* C4 C#4 D4 D#4 E4 */
            false, true, false, true, false, true, false, /* F4 F#4 G4 G#4 A4 A#4 B4 */
            false, true, false, true, false,              /* C5 C#5 D5 D#5 E5 */
            false, true, false                            /* F5 F#5 G5 */
        };
        const Rect kb = rectKeyboard();
        const float kw = kb.w / 16.0f;
        const float bw = kw * 0.62f;
        const float bh = kb.h * 0.60f;
        int widx = 0;
        for (int k = 0; k < 27; ++k) {
            if (!IS_BLACK[k]) {
                keys.push_back({{kb.x + widx * kw, kb.y, kw - 1.5f, kb.h}, k, false, uint8_t(k)});
                ++widx;
            }
        }
        widx = 0;
        for (int k = 0; k < 27; ++k) {
            if (!IS_BLACK[k]) {
                ++widx;
            } else {
                float bx = kb.x + widx * kw - bw * 0.5f;
                keys.push_back({{bx, kb.y, bw, bh}, k, true, uint8_t(k)});
            }
        }
    }

    /* ---------- Canonical 1360x880 Layout Geometry ---------- */
    static Rect rectHeader()       { return {14, 8, 1332, 30}; }
    static Rect rectLeftRail()     { return {14, 44, 248, 588}; }
    static Rect rectCenterFrame()  { return {272, 44, 716, 588}; }
    static Rect rectLcd()          { return {302, 48, 656, 492}; } /* 4:3 exact aspect for 800x600 */
    static Rect rectRightRail()    { return {998, 44, 348, 588}; }

    /* Left Rail Controls */
    static Rect rectLeftPrstBtn()  { return {24, 54, 228, 34}; }
    static Rect rectLeftMutBtn()   { return {24, 96, 140, 36}; }
    static Rect rectLeftMutCfg()   { return {170, 96, 82, 36}; }
    static Rect rectRailEnc(int i) {
        int col = i % 2, row = i / 2;
        return {28.0f + col * 114.0f, 142.0f + row * 72.0f, 104.0f, 66.0f};
    }
    static Rect rectNavBtn(int i) {
        /* 0:HOME, 1:EDIT, 2:FX, 3:SEQ, 4:MENU, 5:BACK */
        int col = i % 3, row = i / 3;
        return {24.0f + col * 77.0f, 292.0f + row * 52.0f, 72.0f, 46.0f};
    }
    static Rect rectLayerBtn(int i) {
        /* 0:ENV, 1:LFO, 2:ARP, 3:GLO */
        int col = i % 2, row = i / 2;
        return {24.0f + col * 116.0f, 404.0f + row * 44.0f, 110.0f, 38.0f};
    }
    static Rect rectUtilBtn(int i) {
        /* 0:SAVE, 1:UNDO, 2:RST */
        return {24.0f + i * 77.0f, 502.0f, 72.0f, 46.0f};
    }
    static Rect rectOctBtn(int i) {
        /* 0:OCT-, 1:OCT+ */
        return {24.0f + i * 116.0f, 558.0f, 110.0f, 46.0f};
    }

    /* Center Strip Encoders */
    static Rect rectStripPrev()    { return {448, 544, 28, 22}; }
    static Rect rectStripMode()    { return {480, 544, 300, 22}; }
    static Rect rectStripNext()    { return {784, 544, 28, 22}; }
    static Rect rectStripEnc(int i){ return {282.0f + i * 87.5f, 568.0f, 82.0f, 62.0f}; }

    /* Right Rail Controls */
    static Rect rectEngPrev()      { return {1008, 54, 66, 34}; }
    static Rect rectEngName()      { return {1078, 54, 192, 34}; }
    static Rect rectEngNext()      { return {1274, 54, 62, 34}; }
    static Rect rectTrackPill(int i) {
        int col = i % 4, row = i / 4;
        return {1008.0f + col * 83.0f, 96.0f + row * 38.0f, 77.0f, 33.0f};
    }
    static Rect rectArpLatch()     { return {1008, 178, 160, 42}; }
    static Rect rectTapTempo()     { return {1176, 178, 160, 42}; }
    static Rect rectRightMutate()  { return {1008, 228, 160, 44}; }
    static Rect rectRightUndo()    { return {1176, 228, 160, 44}; }
    static Rect rectPlayStop()     { return {1008, 280, 160, 56}; }
    static Rect rectRec()          { return {1176, 280, 160, 56}; }
    static Rect rectRightPrst()    { return {1008, 344, 160, 52}; }
    static Rect rectPanic()        { return {1176, 344, 160, 52}; }
    static Rect rectPagePrev()     { return {1008, 404, 104, 38}; }
    static Rect rectPageNext()     { return {1120, 404, 104, 38}; }
    static Rect rectHelpBtn()      { return {1232, 404, 104, 38}; }
    static Rect rectWsPill()       { return {1008, 456, 86, 42}; }
    static Rect rectDeckBtn()      { return {1102, 456, 114, 42}; }
    static Rect rectHideKbBtn()    { return {1224, 456, 112, 42}; }
    static Rect rectMutSectPill(int i) {
        /* 6 mutate sections in 3x2 grid */
        int col = i % 3, row = i / 3;
        return {1008.0f + col * 110.0f, 514.0f + row * 34.0f, 104.0f, 29.0f};
    }
    static Rect rectMutWildPill()  { return {1008, 586, 328, 30}; }

    /* Bottom Hardware Control Strip */
    static Rect rectPitchWheel()   { return {20, 646, 56, 214}; }
    static Rect rectModWheel()     { return {84, 646, 56, 214}; }
    Rect rectPadBox() const {
        return kb_hidden ? Rect{152, 644, 620, 218} : Rect{152, 644, 368, 218};
    }
    Rect rectPadModeBtn(int m) const {
        Rect b = rectPadBox();
        float pw = (b.w - 16.0f) / 4.0f;
        return {b.x + 4.0f + m * pw, b.y + 4.0f, pw - 4.0f, 24.0f};
    }
    Rect rectPad(int idx) const {
        Rect b = rectPadBox();
        int col = idx % 4, row = idx / 4;
        float top = b.y + 34.0f;
        float pw = (b.w - 20.0f) / 4.0f;
        float ph = (b.h - 46.0f) / 4.0f;
        return {b.x + 4.0f + col * (pw + 4.0f), top + row * (ph + 3.0f), pw, ph};
    }
    static Rect rectKbPanel()      { return {530, 644, 816, 218}; }
    static Rect rectKbHoldBtn()    { return {1276, 650, 62, 24}; }
    static Rect rectKeyboard()     { return {538, 680, 800, 174}; }

    /* Studio Deck — Geometry A Center-LCD Hardware Cockpit (1360x880 canonical) */
    static Rect rectDeckPanel()          { return {8, 8, 1344, 864}; }
    static Rect rectDeckHdrTitle()       { return {16, 16, 258, 34}; }
    static Rect rectDeckTab(int i)       { return {282.0f + i * 98.0f, 16.0f, 90.0f, 34.0f}; }
    static Rect rectDeckLcdSync()        { return {876, 16, 90, 34}; }
    static Rect rectDeckTrack(int i)     { return {974.0f + i * 36.0f, 16.0f, 33.0f, 34.0f}; }
    static Rect rectDeckClose()          { return {1268, 16, 76, 34}; }

    /* Upper 3-Zone Hardware Row (y=58..512, exact 4:3 zero-sidebar Center LCD) */
    static Rect rectDeckCoreBox()        { return {16, 58, 354, 224}; }
    static Rect rectDeckCoreEnc(int i)   {
        int col = i % 2, row = i / 2;
        return {32.0f + col * 168.0f, 84.0f + row * 72.0f, 154.0f, 66.0f};
    }
    static Rect rectDeckCoreBtn(int i)   { return {24.0f + i * 85.0f, 240.0f, 80.0f, 32.0f}; }
    static Rect rectDeckBankABox()       { return {16, 288, 354, 224}; }
    static Rect rectDeckCenterBox()      { return {378, 58, 604, 454}; }
    static Rect rectDeckLcd()            { return {380, 60, 600, 450}; } /* 4:3 exact zero-sidebar */
    static Rect rectDeckLcdUtilBtn(int i){
        /* 0:MUTATE, 1:UNDO, 2:RST — placed in lower E1..E8 header band outside LCD */
        return {448.0f + i * 80.0f, 521.0f, 74.0f, 22.0f};
    }
    static Rect rectDeckBankB1Box()      { return {990, 58, 354, 224}; }
    static Rect rectDeckBankB2Box()      { return {990, 288, 354, 224}; }

    static Rect rectDeckKnob(int i, int total) {
        (void)total;
        if (i < 4) {
            int col = i % 2, row = i / 2;
            return {32.0f + col * 168.0f, 318.0f + row * 94.0f, 154.0f, 88.0f};
        }
        int bank = (i - 4) / 4;
        int local = (i - 4) % 4;
        int col = local % 2, row = local / 2;
        float topY = (bank == 0) ? 88.0f : 318.0f;
        return {1006.0f + col * 168.0f, topY + row * 94.0f, 154.0f, 88.0f};
    }

    /* Lower Full-Width Console Row 1 (E1..E8 Strip, y=518..672) & Row 2 (y=680..862) */
    static Rect rectDeckStripBox()       { return {16, 518, 1328, 154}; }
    static Rect rectDeckStripMode(int m) { return {1046.0f + m * 98.0f, 521.0f, 92.0f, 22.0f}; }
    static Rect rectDeckStripEnc(int i)  { return {26.0f + i * 164.0f, 550.0f, 154.0f, 116.0f}; }
    static Rect rectDeckBotBox()         { return {16, 678, 1328, 186}; }
    static Rect rectDeckBotFader(int i)  { return {34.0f + i * 106.0f, 712.0f, 92.0f, 140.0f}; }
    static Rect rectDeckBotAction(int i) {
        int col = i % 2, row = i / 2;
        return {904.0f + col * 212.0f, 720.0f + row * 64.0f, 200.0f, 52.0f};
    }
    static Rect rectDeckModRow(int i) {
        int col = i % 2, row = i / 4;
        return {28.0f + col * 654.0f, 706.0f + row * 38.0f, 640.0f, 34.0f};
    }
    static Rect rectDeckMutBtn(int i) {
        /* 0: SMART MUTATE, 1: WILD MUTATE, 2: UNDO, 3: RST SOUND */
        return {28.0f + i * 326.0f, 708.0f, 314.0f, 44.0f};
    }
    static Rect rectDeckSeqPad(int i) {
        return {28.0f + i * 81.5f, 768.0f, 74.0f, 82.0f};
    }

    /* Preset Browser Overlay */
    static Rect rectPbPanel()      { return {54, 48, 1252, 804}; }
    static Rect rectPbClose()      { return {1200, 62, 88, 32}; }
    static Rect rectPbTrack(int i) { return {660.0f + i * 54.0f, 62.0f, 48.0f, 32.0f}; }
    static Rect rectPbPrev()       { return {860, 108, 96, 32}; }
    static Rect rectPbNext()       { return {964, 108, 96, 32}; }
    static Rect rectPbInit()       { return {1068, 108, 96, 32}; }
    static Rect rectPbFamily(int i){ return {74.0f, 184.0f + i * 66.0f, 252.0f, 58.0f}; }
    static Rect rectPbEngine(int i){ return {348.0f, 184.0f + i * 44.0f, 310.0f, 38.0f}; }
    static Rect rectPbPatch(int i) { return {680.0f, 184.0f + i * 44.0f, 600.0f, 38.0f}; }

    /* Mutate Config Popover (when clicking gear/MUT CFG) */
    static Rect rectMutPop()       { return {34, 140, 260, 250}; }

    /* ---------- Coordinate Mapping ---------- */
    void toCanonical(int px, int py, float &cx, float &cy) const {
        float w = (win_w > 0) ? float(win_w) : float(FL_DAW_GUI_CANONICAL_W);
        float h = (win_h > 0) ? float(win_h) : float(FL_DAW_GUI_CANONICAL_H);
        cx = float(px) * float(FL_DAW_GUI_CANONICAL_W) / w;
        cy = float(py) * float(FL_DAW_GUI_CANONICAL_H) / h;
    }

    void fromCanonicalRect(Rect cr, int *x, int *y, int *w, int *h) const {
        float sx = float(win_w) / float(FL_DAW_GUI_CANONICAL_W);
        float sy = float(win_h) / float(FL_DAW_GUI_CANONICAL_H);
        if (x) *x = int(std::lround(cr.x * sx));
        if (y) *y = int(std::lround(cr.y * sy));
        if (w) *w = int(std::lround(cr.w * sx));
        if (h) *h = int(std::lround(cr.h * sy));
    }

    int getControlRect(int ctrl_id, int *x, int *y, int *w, int *h) const {
        Rect r{};
        switch (ctrl_id) {
        case FL_DAW_GUI_CTRL_LCD:            r = rectLcd(); break;
        case FL_DAW_GUI_CTRL_MOD_WHEEL:      r = rectModWheel(); break;
        case FL_DAW_GUI_CTRL_PITCH_WHEEL:    r = rectPitchWheel(); break;
        case FL_DAW_GUI_CTRL_RST:            r = rectUtilBtn(2); break;
        case FL_DAW_GUI_CTRL_PRST:           r = rectRightPrst(); break;
        case FL_DAW_GUI_CTRL_DECK:           r = rectDeckBtn(); break;
        case FL_DAW_GUI_CTRL_HIDE_KB:        r = rectHideKbBtn(); break;
        case FL_DAW_GUI_CTRL_T5:             r = rectTrackPill(4); break;
        case FL_DAW_GUI_CTRL_PLAY:           r = rectPlayStop(); break;
        case FL_DAW_GUI_CTRL_REC:            r = rectRec(); break;
        case FL_DAW_GUI_CTRL_PANIC:          r = rectPanic(); break;
        case FL_DAW_GUI_CTRL_MUTATE:         r = rectRightMutate(); break;
        case FL_DAW_GUI_CTRL_MUT_CFG:        r = rectLeftMutCfg(); break;
        case FL_DAW_GUI_CTRL_HOME:           r = rectNavBtn(0); break;
        case FL_DAW_GUI_CTRL_EDIT:           r = rectNavBtn(1); break;
        case FL_DAW_GUI_CTRL_FX:             r = rectNavBtn(2); break;
        case FL_DAW_GUI_CTRL_SEQ:            r = rectNavBtn(3); break;
        case FL_DAW_GUI_CTRL_MENU:           r = rectNavBtn(4); break;
        case FL_DAW_GUI_CTRL_BACK:           r = rectNavBtn(5); break;
        case FL_DAW_GUI_CTRL_KEYBOARD:       r = rectKeyboard(); break;
        case FL_DAW_GUI_CTRL_PADS:           r = rectPadBox(); break;
        case FL_DAW_GUI_CTRL_DECK_TAB0:      r = rectDeckTab(0); break;
        case FL_DAW_GUI_CTRL_DECK_TAB1:      r = rectDeckTab(1); break;
        case FL_DAW_GUI_CTRL_DECK_TAB2:      r = rectDeckTab(2); break;
        case FL_DAW_GUI_CTRL_DECK_TAB3:      r = rectDeckTab(3); break;
        case FL_DAW_GUI_CTRL_DECK_TAB4:      r = rectDeckTab(4); break;
        case FL_DAW_GUI_CTRL_DECK_TAB5:      r = rectDeckTab(5); break;
        case FL_DAW_GUI_CTRL_PB_CLOSE:       r = rectPbClose(); break;
        case FL_DAW_GUI_CTRL_PB_FIRST_PATCH: r = rectPbPatch(0); break;
        default: return 0;
        }
        fromCanonicalRect(r, x, y, w, h);
        return 1;
    }

    /* ---------- Sync Firmware Telemetry ---------- */
    void syncTelemetry() {
        if (!core) return;
        fl_daw_get_telemetry(core, &telem);
        if (telem.sound_gen != last_sound_gen) {
            last_sound_gen = telem.sound_gen;
            pb_engine = telem.active_engine;
        }
        mod_wheel = telem.mod_wheel;
        pitch_bend = telem.pitch_bend;
    }

    std::vector<uint32_t> filteredEngines() const {
        std::vector<uint32_t> out;
        if (pb_family == 0) {
            uint32_t n = fl_daw_shown_engine_count();
            for (uint32_t i = 0; i < n; ++i)
                out.push_back(fl_daw_shown_engine_id(i));
        } else {
            uint32_t start = 0, cnt = 0;
            fl_daw_family_range(uint32_t(pb_family - 1), &start, &cnt);
            for (uint32_t i = 0; i < cnt; ++i)
                out.push_back(fl_daw_shown_engine_id(start + i));
        }
        return out;
    }

    /* ---------- Input Handling ---------- */
    void notifyParam(uint32_t pid, double val) {
        if (param_cb) param_cb(param_user, pid, val);
    }

    void triggerPad(int idx, bool down) {
        if (!core || idx < 0 || idx >= 16) return;
        uint8_t ch = uint8_t(telem.active_track & 0x0Fu);
        if (pad_mode == 0) {
            /* TRIG: 16 chromatic notes from C3 + octave*12 */
            int note = std::clamp(48 + int(telem.octave) * 12 + idx, 0, 127);
            fl_daw_midi_msg(core, uint8_t((down ? 0x90u : 0x80u) | ch), uint8_t(note), down ? 108 : 0);
        } else if (pad_mode == 1) {
            /* CHORD: 4-note voicings */
            static const int ROOTS[16] = {48,50,52,53, 55,57,59,60, 62,64,65,67, 69,71,72,74};
            static const int IV[4][3] = {{0,4,7}, {0,3,7}, {0,4,7}, {0,5,7}};
            int r = ROOTS[idx] + int(telem.octave) * 12;
            const int *iv = IV[idx % 4];
            for (int k = 0; k < 3; ++k) {
                int n = std::clamp(r + iv[k], 0, 127);
                fl_daw_midi_msg(core, uint8_t((down ? 0x90u : 0x80u) | ch), uint8_t(n), down ? 100 : 0);
            }
        } else if (pad_mode == 2 && down) {
            /* SCENE: T1..T8 select / Play / Stop / Panic / Mutate */
            if (idx < 8) fl_daw_select_track(core, uint32_t(idx));
            else if (idx == 8) fl_daw_set_play_stop(core, -1);
            else if (idx == 9) fl_daw_set_rec(core, -1);
            else if (idx == 10) fl_daw_mutate(core, int(telem.mut_sect), int(telem.mut_wild), 0);
            else if (idx == 11) fl_daw_panic(core);
            else fl_daw_step_preset(core, (idx % 2) ? 1 : -1);
        } else if (pad_mode == 3 && down) {
            /* FX: cycle insert / macro boost / delay throw */
            if (idx < 8) {
                float cur = (float(telem.macros[idx]) + 100.0f) / 200.0f;
                float nxt = (cur > 0.7f) ? 0.5f : 0.85f;
                double plain = -100.0 + double(nxt) * 200.0;
                fl_daw_set_param(core, uint32_t(idx), plain);
                notifyParam(uint32_t(idx), plain);
            } else {
                fl_daw_deck_set_param(core, 4, uint32_t(idx - 8), 0.75f);
            }
        }
    }

    int keyAtPoint(float cx, float cy) const {
        if (kb_hidden) return -1;
        for (auto it = keys.rbegin(); it != keys.rend(); ++it) {
            if (it->r.contains(cx, cy))
                return it->key_idx;
        }
        return -1;
    }

    void triggerKey(int key_idx, bool down) {
        if (!core || key_idx < 0 || key_idx >= 27) return;
        int note = std::clamp(53 + int(telem.octave) * 12 + key_idx, 0, 127); /* F3 = 53 */
        uint8_t ch = uint8_t(telem.active_track & 0x0Fu);
        fl_daw_midi_msg(core, uint8_t((down ? 0x90u : 0x80u) | ch), uint8_t(note), down ? 104 : 0);
    }

    void applyWheelDrag(DragKind kind, float cy) {
        if (!core) return;
        if (kind == DragKind::PitchWheel) {
            Rect r = rectPitchWheel();
            float t = std::clamp(1.0f - (cy - (r.y + 12.0f)) / (r.h - 44.0f), 0.0f, 1.0f);
            uint16_t pb = uint16_t(std::lround(t * 16383.0f));
            pitch_bend = pb;
            fl_daw_set_pitch_bend(core, pb);
        } else if (kind == DragKind::ModWheel) {
            Rect r = rectModWheel();
            float t = std::clamp(1.0f - (cy - (r.y + 12.0f)) / (r.h - 44.0f), 0.0f, 1.0f);
            uint8_t mw = uint8_t(std::lround(t * 127.0f));
            mod_wheel = mw;
            fl_daw_set_mod_wheel(core, mw);
        }
    }

    void applyRailEncDelta(int idx, int delta) {
        if (!core || delta == 0) return;
        if (idx == 0) {
            double v = std::clamp(fl_daw_get_param(core, FL_DAW_PARAM_MASTER) + delta * 24.0, 0.0, 1023.0);
            fl_daw_set_param(core, FL_DAW_PARAM_MASTER, v);
            notifyParam(FL_DAW_PARAM_MASTER, v);
        } else if (idx >= 1 && idx <= 3) {
            fl_daw_perf_quad_adjust(core, idx, delta);
        }
    }

    void applyStripEncDelta(int idx, int delta) {
        if (!core || delta == 0) return;
        if (macro_strip_mode) {
            double v = std::clamp(fl_daw_get_param(core, uint32_t(idx)) + delta * 5.0, -100.0, 100.0);
            fl_daw_set_param(core, uint32_t(idx), v);
            notifyParam(uint32_t(idx), v);
        } else {
            if (idx < 4) {
                fl_daw_encoder(core, FL_DAW_ENC_K1 + idx, delta);
            } else {
                uint32_t t_idx = uint32_t(idx - 4);
                fl_daw_select_track(core, t_idx);
                float cur = float(telem.knobs[idx].ratio_1000) / 1000.0f;
                fl_daw_deck_set_param(core, 5, 0, std::clamp(cur + delta * 0.03f, 0.0f, 1.0f));
            }
        }
    }

    int onMouseDown(int px, int py, int button) {
        (void)button;
        if (!core) return 0;
        syncTelemetry();
        float cx = 0, cy = 0;
        toCanonical(px, py, cx, cy);

        /* 1. Preset Browser Overlay */
        if (preset_open) {
            if (rectPbClose().contains(cx, cy)) { preset_open = false; return 1; }
            for (int i = 0; i < 8; ++i) {
                if (rectPbTrack(i).contains(cx, cy)) {
                    fl_daw_select_track(core, uint32_t(i));
                    return 1;
                }
            }
            if (rectPbPrev().contains(cx, cy)) { fl_daw_step_preset(core, -1); return 1; }
            if (rectPbNext().contains(cx, cy)) { fl_daw_step_preset(core, 1); return 1; }
            if (rectPbInit().contains(cx, cy)) {
                fl_daw_select_preset(core, pb_engine, FL_DAW_PRESET_INIT_SLOT);
                mod_wheel = 0;
                return 1;
            }
            uint32_t famN = fl_daw_family_count();
            for (int i = 0; i <= int(famN) && i < 9; ++i) {
                if (rectPbFamily(i).contains(cx, cy)) {
                    pb_family = i;
                    pb_eng_scroll = 0;
                    pb_prst_scroll = 0;
                    auto engs = filteredEngines();
                    if (!engs.empty()) pb_engine = engs[0];
                    return 1;
                }
            }
            auto engs = filteredEngines();
            for (int row = 0; row < 14; ++row) {
                int idx = pb_eng_scroll + row;
                if (idx >= int(engs.size())) break;
                if (rectPbEngine(row).contains(cx, cy)) {
                    pb_engine = engs[size_t(idx)];
                    pb_prst_scroll = 0;
                    fl_daw_select_engine(core, pb_engine);
                    mod_wheel = 0;
                    return 1;
                }
            }
            uint32_t pcnt = fl_daw_preset_count(pb_engine);
            for (int row = 0; row < 14; ++row) {
                int idx = pb_prst_scroll + row;
                if (idx >= int(pcnt)) break;
                if (rectPbPatch(row).contains(cx, cy)) {
                    fl_daw_select_preset(core, pb_engine, uint32_t(idx));
                    mod_wheel = 0;
                    return 1;
                }
            }
            if (!rectPbPanel().contains(cx, cy)) preset_open = false;
            return 1;
        }

        /* 2. Studio Deck Overlay (Geometry A Center-LCD Hardware Cockpit) */
        if (deck_open) {
            if (rectDeckClose().contains(cx, cy)) { deck_open = false; return 1; }
            if (rectDeckLcdSync().contains(cx, cy)) { deck_lcd_sync = !deck_lcd_sync; return 1; }
            for (int i = 0; i < 8; ++i) {
                if (rectDeckTrack(i).contains(cx, cy)) {
                    fl_daw_select_track(core, uint32_t(i));
                    return 1;
                }
            }
            for (int i = 0; i < 6; ++i) {
                if (rectDeckTab(i).contains(cx, cy)) {
                    deck_tab = i;
                    if (deck_lcd_sync) {
                        static const int TAB_NAV[6] = {
                            FL_DAW_NAV_EDIT, FL_DAW_NAV_EDIT, FL_DAW_NAV_ENV,
                            FL_DAW_NAV_LFO,  FL_DAW_NAV_FX,   FL_DAW_NAV_SEQ
                        };
                        fl_daw_set_page_nav(core, TAB_NAV[i]);
                    }
                    return 1;
                }
            }
            Rect dlcd = rectDeckLcd();
            if (dlcd.contains(cx, cy)) {
                int tx = std::clamp(int((cx - dlcd.x) * 800.0f / dlcd.w), 0, 799);
                int ty = std::clamp(int((cy - dlcd.y) * 600.0f / dlcd.h), 0, 599);
                fl_daw_touch(core, FL_DAW_TOUCH_DOWN, tx, ty);
                drag_kind = DragKind::DeckLcdTouch;
                return 1;
            }
            if (rectDeckLcdUtilBtn(0).contains(cx, cy)) { fl_daw_mutate(core, int(telem.mut_sect), int(telem.mut_wild), 0); return 1; }
            if (rectDeckLcdUtilBtn(1).contains(cx, cy)) { fl_daw_mutate(core, int(telem.mut_sect), int(telem.mut_wild), 1); return 1; }
            if (rectDeckLcdUtilBtn(2).contains(cx, cy)) { fl_daw_reset_sound(core); mod_wheel = 0; return 1; }

            /* Fixed Core Nav Encoders & Buttons */
            for (int i = 0; i < 4; ++i) {
                if (rectDeckCoreEnc(i).contains(cx, cy)) {
                    drag_kind = DragKind::DeckCoreEnc;
                    drag_index = i;
                    drag_start_y = cy;
                    return 1;
                }
            }
            if (rectDeckCoreBtn(0).contains(cx, cy)) { fl_daw_set_page_nav(core, FL_DAW_NAV_PAGE_PREV); return 1; }
            if (rectDeckCoreBtn(1).contains(cx, cy)) { fl_daw_set_page_nav(core, FL_DAW_NAV_PAGE_NEXT); return 1; }
            if (rectDeckCoreBtn(2).contains(cx, cy)) { fl_daw_step_preset(core, -1); return 1; }
            if (rectDeckCoreBtn(3).contains(cx, cy)) { fl_daw_step_preset(core, 1); return 1; }

            /* Lower E1..E8 Strip Mode & Knobs */
            for (int m = 0; m < 3; ++m) {
                if (rectDeckStripMode(m).contains(cx, cy)) { deck_strip_mode = m; return 1; }
            }
            for (int i = 0; i < 8; ++i) {
                if (rectDeckStripEnc(i).contains(cx, cy)) {
                    drag_kind = DragKind::DeckStripKnob;
                    drag_index = i;
                    drag_start_y = cy;
                    if (deck_strip_mode == 0) {
                        fl_daw_deck_param_t dp{};
                        fl_daw_deck_get_param(core, deck_tab, uint32_t(i), &dp);
                        drag_start_val = dp.norm;
                    }
                    return 1;
                }
            }

            if (deck_tab == 5) {
                if (rectDeckMutBtn(0).contains(cx, cy)) { fl_daw_mutate(core, int(telem.mut_sect), 0, 0); return 1; }
                if (rectDeckMutBtn(1).contains(cx, cy)) { fl_daw_mutate(core, int(telem.mut_sect), 1, 0); return 1; }
                if (rectDeckMutBtn(2).contains(cx, cy)) { fl_daw_mutate(core, int(telem.mut_sect), 0, 1); return 1; }
                if (rectDeckMutBtn(3).contains(cx, cy)) { fl_daw_reset_sound(core); mod_wheel = 0; return 1; }
                for (int s = 0; s < 16; ++s) {
                    if (rectDeckSeqPad(s).contains(cx, cy)) {
                        active_pad = s;
                        triggerPad(s, true);
                        return 1;
                    }
                }
            } else if (deck_tab == 3) {
                uint32_t mcnt = fl_daw_mod_slot_count();
                for (int i = 0; i < int(mcnt) && i < 8; ++i) {
                    Rect row = rectDeckModRow(i);
                    if (row.contains(cx, cy)) {
                        fl_daw_mod_slot_t ms{};
                        fl_daw_mod_slot_get(core, uint32_t(i), &ms);
                        Rect srcBtn{row.x + 92, row.y + 4, 150, 26};
                        Rect dstBtn{row.x + 260, row.y + 4, 150, 26};
                        Rect amtBtn{row.x + 418, row.y + 4, 118, 26};
                        Rect bypBtn{row.x + 542, row.y + 4, 88, 26};
                        if (srcBtn.contains(cx, cy)) fl_daw_mod_slot_set(core, uint32_t(i), 1, 0, ms.amt, 0);
                        else if (dstBtn.contains(cx, cy)) fl_daw_mod_slot_set(core, uint32_t(i), 0, 1, ms.amt, 0);
                        else if (bypBtn.contains(cx, cy)) fl_daw_mod_slot_set(core, uint32_t(i), 0, 0, ms.amt, 1);
                        else if (amtBtn.contains(cx, cy)) {
                            float t = std::clamp((cx - amtBtn.x) / amtBtn.w, 0.0f, 1.0f);
                            int8_t na = int8_t(std::lround(-100.0f + t * 200.0f));
                            fl_daw_mod_slot_set(core, uint32_t(i), 0, 0, na, 0);
                        }
                        return 1;
                    }
                }
            } else {
                for (int f = 0; f < 8; ++f) {
                    Rect fr = rectDeckBotFader(f);
                    if (fr.contains(cx, cy)) {
                        drag_kind = DragKind::DeckFader;
                        drag_index = f;
                        float n = std::clamp(1.0f - (cy - (fr.y + 24.0f)) / (fr.h - 48.0f), 0.0f, 1.0f);
                        if (deck_tab != 4) fl_daw_deck_set_param(core, deck_tab, uint32_t(f), n);
                        else {
                            fl_daw_select_track(core, uint32_t(f));
                            fl_daw_deck_set_param(core, 5, 0, n);
                        }
                        return 1;
                    }
                }
                if (rectDeckBotAction(0).contains(cx, cy)) { fl_daw_set_play_stop(core, -1); return 1; }
                if (rectDeckBotAction(1).contains(cx, cy)) { fl_daw_panic(core); return 1; }
                if (rectDeckBotAction(2).contains(cx, cy)) { fl_daw_mutate(core, int(telem.mut_sect), 0, 0); return 1; }
                if (rectDeckBotAction(3).contains(cx, cy)) { fl_daw_reset_sound(core); mod_wheel = 0; return 1; }
            }

            uint32_t pcnt = fl_daw_deck_param_count(deck_tab);
            for (int i = 0; i < int(pcnt); ++i) {
                Rect kr = rectDeckKnob(i, int(pcnt));
                if (kr.contains(cx, cy)) {
                    fl_daw_deck_param_t dp{};
                    fl_daw_deck_get_param(core, deck_tab, uint32_t(i), &dp);
                    drag_kind = DragKind::DeckKnob;
                    drag_index = i;
                    drag_start_y = cy;
                    drag_start_val = dp.norm;
                    return 1;
                }
            }
            return 1;
        }

        /* 3. Mutate Config Popover if open */
        if (mut_cfg_open) {
            Rect pop = rectMutPop();
            if (pop.contains(cx, cy)) {
                for (int i = 0; i < 6; ++i) {
                    Rect pill{pop.x + 14 + (i % 2) * 118.0f, pop.y + 44 + (i / 2) * 40.0f, 110.0f, 32.0f};
                    if (pill.contains(cx, cy)) {
                        fl_daw_mutate(core, i, int(telem.mut_wild), 0);
                        return 1;
                    }
                }
                Rect wbtn{pop.x + 14, pop.y + 174, 232, 34};
                if (wbtn.contains(cx, cy)) {
                    fl_daw_mutate(core, int(telem.mut_sect), !telem.mut_wild, 0);
                    return 1;
                }
                mut_cfg_open = false;
                return 1;
            }
            mut_cfg_open = false;
        }

        /* 4. Interactive 800x600 Firmware LCD */
        Rect lcd = rectLcd();
        if (lcd.contains(cx, cy)) {
            int tx = std::clamp(int((cx - lcd.x) * 800.0f / lcd.w), 0, 799);
            int ty = std::clamp(int((cy - lcd.y) * 600.0f / lcd.h), 0, 599);
            fl_daw_touch(core, FL_DAW_TOUCH_DOWN, tx, ty);
            drag_kind = DragKind::LcdTouch;
            return 1;
        }

        /* 5. Left Rail */
        if (rectLeftPrstBtn().contains(cx, cy)) { pb_engine = telem.active_engine; preset_open = true; return 1; }
        if (rectLeftMutBtn().contains(cx, cy))  { fl_daw_mutate(core, int(telem.mut_sect), int(telem.mut_wild), 0); return 1; }
        if (rectLeftMutCfg().contains(cx, cy))  { mut_cfg_open = !mut_cfg_open; return 1; }
        for (int i = 0; i < 4; ++i) {
            if (rectRailEnc(i).contains(cx, cy)) {
                drag_kind = DragKind::RailEnc;
                drag_index = i;
                drag_start_y = cy;
                if (i == 0) drag_start_val = float(telem.master_adc) / 1023.0f;
                return 1;
            }
        }
        {
            static const int NAV_CMDS[6] = {
                FL_DAW_NAV_HOME, FL_DAW_NAV_EDIT, FL_DAW_NAV_FX,
                FL_DAW_NAV_SEQ,  FL_DAW_NAV_MENU, FL_DAW_NAV_BACK
            };
            for (int i = 0; i < 6; ++i) {
                if (rectNavBtn(i).contains(cx, cy)) {
                    fl_daw_set_page_nav(core, NAV_CMDS[i]);
                    return 1;
                }
            }
        }
        {
            static const int LAYER_CMDS[4] = {FL_DAW_NAV_ENV, FL_DAW_NAV_LFO, FL_DAW_NAV_ARP, FL_DAW_NAV_GLO};
            for (int i = 0; i < 4; ++i) {
                if (rectLayerBtn(i).contains(cx, cy)) {
                    fl_daw_set_page_nav(core, LAYER_CMDS[i]);
                    return 1;
                }
            }
        }
        if (rectUtilBtn(0).contains(cx, cy)) { fl_daw_set_page_nav(core, FL_DAW_NAV_SAVE); return 1; }
        if (rectUtilBtn(1).contains(cx, cy)) { fl_daw_set_page_nav(core, FL_DAW_NAV_UNDO); return 1; }
        if (rectUtilBtn(2).contains(cx, cy)) {
            fl_daw_reset_sound(core);
            mod_wheel = 0;
            return 1;
        }
        if (rectOctBtn(0).contains(cx, cy)) { fl_daw_set_octave(core, -1); return 1; }
        if (rectOctBtn(1).contains(cx, cy)) { fl_daw_set_octave(core, +1); return 1; }

        /* 6. Center 8-Encoder Strip */
        if (rectStripPrev().contains(cx, cy) || rectStripMode().contains(cx, cy) || rectStripNext().contains(cx, cy)) {
            macro_strip_mode = !macro_strip_mode;
            return 1;
        }
        for (int i = 0; i < 8; ++i) {
            if (rectStripEnc(i).contains(cx, cy)) {
                drag_kind = DragKind::StripEnc;
                drag_index = i;
                drag_start_y = cy;
                return 1;
            }
        }

        /* 7. Right Rail */
        if (rectEngPrev().contains(cx, cy)) { fl_daw_step_engine(core, -1); mod_wheel = 0; return 1; }
        if (rectEngName().contains(cx, cy)) { pb_engine = telem.active_engine; preset_open = true; return 1; }
        if (rectEngNext().contains(cx, cy)) { fl_daw_step_engine(core, +1); mod_wheel = 0; return 1; }
        for (int i = 0; i < 8; ++i) {
            if (rectTrackPill(i).contains(cx, cy)) {
                fl_daw_select_track(core, uint32_t(i));
                notifyParam(FL_DAW_PARAM_TRACK, double(i));
                return 1;
            }
        }
        if (rectArpLatch().contains(cx, cy))  { fl_daw_set_arp_latch(core, -1); return 1; }
        if (rectTapTempo().contains(cx, cy))  { fl_daw_tap_tempo(core); return 1; }
        if (rectRightMutate().contains(cx, cy)) { fl_daw_mutate(core, int(telem.mut_sect), int(telem.mut_wild), 0); return 1; }
        if (rectRightUndo().contains(cx, cy)) { fl_daw_mutate(core, int(telem.mut_sect), int(telem.mut_wild), 1); return 1; }
        if (rectPlayStop().contains(cx, cy))  { fl_daw_set_play_stop(core, -1); return 1; }
        if (rectRec().contains(cx, cy))       { fl_daw_set_rec(core, -1); return 1; }
        if (rectRightPrst().contains(cx, cy)) { pb_engine = telem.active_engine; preset_open = true; return 1; }
        if (rectPanic().contains(cx, cy))     { fl_daw_panic(core); return 1; }
        if (rectPagePrev().contains(cx, cy))  { fl_daw_set_page_nav(core, FL_DAW_NAV_PAGE_PREV); return 1; }
        if (rectPageNext().contains(cx, cy))  { fl_daw_set_page_nav(core, FL_DAW_NAV_PAGE_NEXT); return 1; }
        if (rectHelpBtn().contains(cx, cy))   { fl_daw_set_page_nav(core, FL_DAW_NAV_HELP); return 1; }
        if (rectDeckBtn().contains(cx, cy))   { deck_open = !deck_open; return 1; }
        if (rectHideKbBtn().contains(cx, cy)) { kb_hidden = !kb_hidden; return 1; }
        for (int i = 0; i < 6; ++i) {
            if (rectMutSectPill(i).contains(cx, cy)) {
                fl_daw_mutate(core, i, int(telem.mut_wild), 0);
                return 1;
            }
        }
        if (rectMutWildPill().contains(cx, cy)) {
            fl_daw_mutate(core, int(telem.mut_sect), !telem.mut_wild, 0);
            return 1;
        }

        /* 8. Bottom Hardware Strip */
        if (rectPitchWheel().contains(cx, cy)) {
            drag_kind = DragKind::PitchWheel;
            applyWheelDrag(DragKind::PitchWheel, cy);
            return 1;
        }
        if (rectModWheel().contains(cx, cy)) {
            drag_kind = DragKind::ModWheel;
            applyWheelDrag(DragKind::ModWheel, cy);
            return 1;
        }
        for (int m = 0; m < 4; ++m) {
            if (rectPadModeBtn(m).contains(cx, cy)) {
                pad_mode = m;
                return 1;
            }
        }
        for (int i = 0; i < 16; ++i) {
            if (rectPad(i).contains(cx, cy)) {
                active_pad = i;
                triggerPad(i, true);
                return 1;
            }
        }
        if (!kb_hidden && rectKbHoldBtn().contains(cx, cy)) {
            kb_hold = !kb_hold;
            return 1;
        }
        int k = keyAtPoint(cx, cy);
        if (k >= 0) {
            drag_kind = DragKind::Keyboard;
            active_key = k;
            triggerKey(k, true);
            return 1;
        }
        return 0;
    }

    int onMouseMove(int px, int py) {
        float cx = 0, cy = 0;
        toCanonical(px, py, cx, cy);
        hover_x = cx;
        hover_y = cy;
        if (!core || drag_kind == DragKind::None) return 0;

        if (drag_kind == DragKind::LcdTouch || drag_kind == DragKind::DeckLcdTouch) {
            Rect lcd = (drag_kind == DragKind::DeckLcdTouch) ? rectDeckLcd() : rectLcd();
            int tx = std::clamp(int((cx - lcd.x) * 800.0f / lcd.w), 0, 799);
            int ty = std::clamp(int((cy - lcd.y) * 600.0f / lcd.h), 0, 599);
            fl_daw_touch(core, FL_DAW_TOUCH_MOVE, tx, ty);
            return 1;
        }
        if (drag_kind == DragKind::PitchWheel || drag_kind == DragKind::ModWheel) {
            applyWheelDrag(drag_kind, cy);
            return 1;
        }
        if (drag_kind == DragKind::DeckKnob) {
            float n = std::clamp(drag_start_val + (drag_start_y - cy) / 140.0f, 0.0f, 1.0f);
            fl_daw_deck_set_param(core, deck_tab, uint32_t(drag_index), n);
            return 1;
        }
        if (drag_kind == DragKind::DeckCoreEnc) {
            int steps = int((drag_start_y - cy) / 10.0f);
            if (steps != 0) {
                applyRailEncDelta(drag_index, steps);
                drag_start_y = cy;
            }
            return 1;
        }
        if (drag_kind == DragKind::DeckStripKnob) {
            if (deck_strip_mode == 0) {
                float n = std::clamp(drag_start_val + (drag_start_y - cy) / 140.0f, 0.0f, 1.0f);
                fl_daw_deck_set_param(core, deck_tab, uint32_t(drag_index), n);
            } else {
                int steps = int((drag_start_y - cy) / 8.0f);
                if (steps != 0) {
                    bool prevMode = macro_strip_mode;
                    macro_strip_mode = (deck_strip_mode == 2);
                    applyStripEncDelta(drag_index, steps);
                    macro_strip_mode = prevMode;
                    drag_start_y = cy;
                }
            }
            return 1;
        }
        if (drag_kind == DragKind::DeckFader) {
            Rect fr = rectDeckBotFader(drag_index);
            float n = std::clamp(1.0f - (cy - (fr.y + 24.0f)) / (fr.h - 48.0f), 0.0f, 1.0f);
            if (deck_tab != 4) fl_daw_deck_set_param(core, deck_tab, uint32_t(drag_index), n);
            else fl_daw_deck_set_param(core, 5, 0, n);
            return 1;
        }
        if (drag_kind == DragKind::RailEnc) {
            int steps = int((drag_start_y - cy) / 10.0f);
            if (steps != 0) {
                applyRailEncDelta(drag_index, steps);
                drag_start_y = cy;
            }
            return 1;
        }
        if (drag_kind == DragKind::StripEnc) {
            int steps = int((drag_start_y - cy) / 8.0f);
            if (steps != 0) {
                applyStripEncDelta(drag_index, steps);
                drag_start_y = cy;
            }
            return 1;
        }
        if (drag_kind == DragKind::Keyboard) {
            int k = keyAtPoint(cx, cy);
            if (k >= 0 && k != active_key) {
                if (active_key >= 0 && !kb_hold) triggerKey(active_key, false);
                active_key = k;
                triggerKey(k, true);
            }
            return 1;
        }
        return 0;
    }

    int onMouseUp(int px, int py, int button) {
        (void)button;
        if (!core) return 0;
        float cx = 0, cy = 0;
        toCanonical(px, py, cx, cy);

        if (active_pad >= 0) {
            triggerPad(active_pad, false);
            active_pad = -1;
        }
        if (drag_kind == DragKind::LcdTouch || drag_kind == DragKind::DeckLcdTouch) {
            Rect lcd = (drag_kind == DragKind::DeckLcdTouch) ? rectDeckLcd() : rectLcd();
            int tx = std::clamp(int((cx - lcd.x) * 800.0f / lcd.w), 0, 799);
            int ty = std::clamp(int((cy - lcd.y) * 600.0f / lcd.h), 0, 599);
            fl_daw_touch(core, FL_DAW_TOUCH_UP, tx, ty);
        } else if (drag_kind == DragKind::PitchWheel) {
            /* Pitch Wheel ALWAYS auto-returns to center 0x2000 on release */
            pitch_bend = 8192u;
            fl_daw_set_pitch_bend(core, 8192u);
        } else if (drag_kind == DragKind::ModWheel) {
            /* Mod Wheel STRICTLY does NOT auto-return on finger/mouse release! */
        } else if (drag_kind == DragKind::Keyboard) {
            if (active_key >= 0 && !kb_hold) triggerKey(active_key, false);
            active_key = -1;
        }
        drag_kind = DragKind::None;
        return 1;
    }

    int onMouseWheel(int px, int py, float delta) {
        if (!core || delta == 0.0f) return 0;
        syncTelemetry();
        float cx = 0, cy = 0;
        toCanonical(px, py, cx, cy);
        int dir = delta > 0.0f ? 1 : -1;

        if (preset_open) {
            if (cx < 670.0f) {
                auto engs = filteredEngines();
                int maxScroll = std::max(0, int(engs.size()) - 14);
                pb_eng_scroll = std::clamp(pb_eng_scroll - dir * 2, 0, maxScroll);
            } else {
                int pcnt = int(fl_daw_preset_count(pb_engine));
                int maxScroll = std::max(0, pcnt - 14);
                pb_prst_scroll = std::clamp(pb_prst_scroll - dir * 3, 0, maxScroll);
            }
            return 1;
        }
        if (deck_open) {
            uint32_t pcnt = fl_daw_deck_param_count(deck_tab);
            for (int i = 0; i < int(pcnt); ++i) {
                if (rectDeckKnob(i, int(pcnt)).contains(cx, cy)) {
                    fl_daw_deck_param_t dp{};
                    fl_daw_deck_get_param(core, deck_tab, uint32_t(i), &dp);
                    fl_daw_deck_set_param(core, deck_tab, uint32_t(i), std::clamp(dp.norm + dir * 0.04f, 0.0f, 1.0f));
                    return 1;
                }
            }
            return 1;
        }
        if (rectModWheel().contains(cx, cy)) {
            int mw = std::clamp(int(mod_wheel) + dir * 6, 0, 127);
            mod_wheel = uint8_t(mw);
            fl_daw_set_mod_wheel(core, mod_wheel);
            return 1;
        }
        for (int i = 0; i < 4; ++i) {
            if (rectRailEnc(i).contains(cx, cy)) {
                applyRailEncDelta(i, dir);
                return 1;
            }
        }
        for (int i = 0; i < 8; ++i) {
            if (rectStripEnc(i).contains(cx, cy)) {
                applyStripEncDelta(i, dir);
                return 1;
            }
        }
        if (rectLcd().contains(cx, cy)) {
            fl_daw_encoder(core, FL_DAW_ENC_SELECT, dir);
            return 1;
        }
        return 0;
    }

    int onKey(int key_code, int down) {
        if (!core) return 0;
        /* Basic ASCII / virtual key audition mapping (Z..M, Q..P) + Space Play/Stop */
        if (key_code == ' ' && down) { fl_daw_set_play_stop(core, -1); return 1; }
        static const int KEY_MAP[][2] = {
            {'Z', 0}, {'S', 1}, {'X', 2}, {'D', 3}, {'C', 4}, {'V', 5}, {'G', 6},
            {'B', 7}, {'H', 8}, {'N', 9}, {'J', 10}, {'M', 11}, {'Q', 12}, {'2', 13},
            {'W', 14}, {'3', 15}, {'E', 16}, {'R', 17}, {'5', 18}, {'T', 19}, {'6', 20},
            {'Y', 21}, {'7', 22}, {'U', 23}, {'I', 24}, {'9', 25}, {'O', 26}
        };
        int uc = (key_code >= 'a' && key_code <= 'z') ? (key_code - 32) : key_code;
        for (auto &km : KEY_MAP) {
            if (km[0] == uc) {
                triggerKey(km[1], down != 0);
                return 1;
            }
        }
        return 0;
    }

    /* ---------- Drawing Helpers ---------- */
    static void drawButton(IGuiDraw &d, Rect r, const char *label, bool active, Color accent,
                           const char *sub = nullptr, bool led_dot = false) {
        Color bg = active ? Color(0xFF1A2836u) : pal::BG_BTN;
        Color br = active ? accent : pal::BORDER;
        d.fillRect(r, bg, 6.0f);
        d.strokeRect(r, br, active ? 1.5f : 1.0f, 6.0f);
        if (led_dot) {
            d.fillCircle(r.x + 12.0f, r.y + r.h * 0.5f, 3.5f, active ? accent : pal::TXT_DIM);
        }
        if (sub && sub[0]) {
            d.drawText({r.x + 4, r.y + 4, r.w - 8, r.h * 0.52f}, label, active ? accent : pal::TXT_PRI, 11.5f, TextAlign::Center, true);
            d.drawText({r.x + 4, r.y + r.h * 0.50f, r.w - 8, r.h * 0.44f}, sub, pal::TXT_SEC, 9.5f, TextAlign::Center, false);
        } else {
            d.drawText(r, label, active ? accent : pal::TXT_PRI, 11.5f, TextAlign::Center, true);
        }
    }

    static Color deckSectionAccent(int tab) {
        switch (tab) {
            case 0: return Color(0xFF35E3C7u); /* OSC Cyan */
            case 1: return Color(0xFF4AA8FFu); /* FLT Azure */
            case 2: return Color(0xFFF5A623u); /* ENV Amber */
            case 3: return Color(0xFFA97BFFu); /* MOD Violet */
            case 4: return Color(0xFF2ED47Au); /* FX Emerald */
            default: return Color(0xFFFF6B5Au); /* SEQ Coral */
        }
    }

    static void drawDeckTabKey(IGuiDraw &d, Rect r, const char *label, bool active, Color secCol) {
        d.fillRect(r, active ? Color(0xFF1A222Eu) : Color(0xFF10141Cu), 5.0f);
        d.strokeRect(r, active ? secCol : Color(0xFF222A37u), active ? 1.2f : 1.0f, 5.0f);
        /* Razor-sharp hardware LED strip along top edge */
        d.fillRect({r.x + 8.0f, r.y + 1.5f, r.w - 16.0f, 2.5f}, active ? secCol : Color(0xFF253040u), 1.0f);
        d.drawText({r.x + 4, r.y + 4, r.w - 8, r.h - 6}, label, active ? pal::TXT_PRI : pal::TXT_SEC, 11.0f, TextAlign::Center, true);
    }

    static void drawKnob(IGuiDraw &d, Rect r, const char *label, const char *val, float norm01, Color arcCol, float radius = 17.0f) {
        float compact = (radius <= 16.5f) ? 1.0f : 0.0f;
        float effRad = compact ? (radius - 2.0f) : radius;
        float cx = r.x + r.w * 0.5f;
        float cy = r.y + r.h * (compact ? 0.52f : 0.48f);
        if (label && label[0])
            d.drawText({r.x, r.y, r.w, compact ? 12.0f : 16.0f}, label, pal::TXT_SEC, compact ? 9.0f : 10.0f, TextAlign::Center, true);

        /* 25-segment discrete LED ring collar */
        const float nClamped = std::clamp(norm01, 0.0f, 1.0f);
        const int ledN = 25;
        const int litIdx = int(nClamped * float(ledN - 1) + 0.5f);
        for (int i = 0; i < ledN; ++i) {
            float deg = 135.0f + (float(i) / float(ledN - 1)) * 270.0f;
            float radA = deg * 3.14159265f / 180.0f;
            float r0 = effRad + 2.5f;
            float r1 = effRad + (compact ? 5.2f : 6.0f);
            Color c = (i <= litIdx) ? arcCol : Color(0xFF1F2733u);
            d.drawLine(cx + std::cos(radA) * r0, cy + std::sin(radA) * r0,
                       cx + std::cos(radA) * r1, cy + std::sin(radA) * r1, c, compact ? 1.6f : 2.1f);
        }

        d.fillCircle(cx, cy, effRad, Color(0xFF181E28u));
        d.strokeCircle(cx, cy, effRad, Color(0xFF2B3545u), 1.2f);
        d.strokeCircle(cx, cy, effRad * 0.80f, Color(0xFF0E1218u), 0.9f);

        float a1 = 135.0f + nClamped * 270.0f;
        float rad = a1 * 3.14159265f / 180.0f;
        float ix = cx + std::cos(rad) * (effRad * 0.30f);
        float iy = cy + std::sin(rad) * (effRad * 0.30f);
        float ox = cx + std::cos(rad) * (effRad * 0.86f);
        float oy = cy + std::sin(rad) * (effRad * 0.86f);
        d.drawLine(ix, iy, ox, oy, arcCol, 2.3f);

        if (val && val[0])
            d.drawText({r.x, r.y + r.h - 13.0f, r.w, 13.0f}, val, pal::TXT_SEC, compact ? 9.0f : 10.0f, TextAlign::Center, false);
    }

    void updateLcdBitmap() {
        if (!core) return;
        if (!fl_daw_render_fb(core, 800, 600, fb_rgb565))
            return;
        for (int i = 0; i < 800 * 600; ++i) {
            uint16_t raw = fb_rgb565[i];
            uint16_t c = uint16_t((raw >> 8) | (raw << 8));
            uint32_t r5 = (c >> 11) & 0x1Fu;
            uint32_t g6 = (c >> 5) & 0x3Fu;
            uint32_t b5 = c & 0x1Fu;
            uint32_t r = (r5 << 3) | (r5 >> 2);
            uint32_t g = (g6 << 2) | (g6 >> 4);
            uint32_t b = (b5 << 3) | (b5 >> 2);
            fb_bgra[i] = 0xFF000000u | (r << 16) | (g << 8) | b;
        }
    }

    void render(IGuiDraw &d) {
        anim_tick++;
        syncTelemetry();
        updateLcdBitmap();

        d.clear(pal::BG_CHASSIS);

        /* Outer Bezel Frame */
        d.strokeRect({4, 4, 1352, 872}, pal::BORDER_SOFT, 1.5f, 10.0f);

        /* Top Header Strip */
        Rect hdr = rectHeader();
        d.fillRect(hdr, pal::BG_RAIL, 6.0f);
        d.strokeRect(hdr, pal::BORDER_SOFT, 1.0f, 6.0f);
        d.fillCircle(hdr.x + 14, hdr.y + 15, 4.0f, pal::GREEN);
        char buf[96];
        std::snprintf(buf, sizeof buf, "NATIVE MC  %u/32v", unsigned(telem.active_voices));
        d.drawText({hdr.x + 24, hdr.y, 150, hdr.h}, buf, pal::GREEN, 10.5f, TextAlign::Left, true);

        std::snprintf(buf, sizeof buf, "T%u · %s · %s",
                      unsigned(telem.active_track + 1), telem.engine_name, telem.preset_name);
        d.drawText({hdr.x + 180, hdr.y, 330, hdr.h}, buf, pal::CYAN, 10.5f, TextAlign::Left, true);

        d.drawText({hdr.x + 520, hdr.y, 300, hdr.h}, "FRANKENLUCCA STUDIO", pal::TXT_PRI, 12.5f, TextAlign::Center, true);

        std::snprintf(buf, sizeof buf, "BPM %d   MST %d%%   OCT %+d   MW %d",
                      int(telem.bpm), int(telem.master_adc * 100 / 1023),
                      int(telem.octave), int(mod_wheel));
        d.drawText({hdr.x + 840, hdr.y, 478, hdr.h}, buf, pal::TXT_SEC, 10.5f, TextAlign::Right, true);

        /* Left Anodized Rail */
        Rect lr = rectLeftRail();
        d.fillRect(lr, pal::BG_RAIL, 8.0f);
        d.strokeRect(lr, pal::BORDER, 1.0f, 8.0f);
        drawButton(d, rectLeftPrstBtn(), "PRESET BROWSER", preset_open, pal::CYAN);
        drawButton(d, rectLeftMutBtn(), "MUTATE", false, pal::AMBER);
        drawButton(d, rectLeftMutCfg(), fl_daw_mut_sect_name(telem.mut_sect), mut_cfg_open, pal::AMBER, telem.mut_wild ? "WILD" : "SMART");

        {
            char vbuf[20];
            std::snprintf(vbuf, sizeof vbuf, "%d%%", int(telem.master_adc * 100 / 1023));
            drawKnob(d, rectRailEnc(0), "MASTER", vbuf, float(telem.master_adc) / 1023.0f, pal::CYAN, 16.0f);
            std::snprintf(vbuf, sizeof vbuf, telem.bpm_locked ? "%d LCK" : "%d", int(telem.bpm));
            drawKnob(d, rectRailEnc(1), "BPM", vbuf, std::clamp(float(telem.bpm - 40) / 200.0f, 0.0f, 1.0f),
                     telem.bpm_locked ? pal::RED : pal::AMBER, 16.0f);
            std::snprintf(vbuf, sizeof vbuf, "%u", unsigned(telem.perf_cut));
            drawKnob(d, rectRailEnc(2), "CUTOFF", vbuf, float(telem.perf_cut) / 127.0f, pal::CYAN, 16.0f);
            std::snprintf(vbuf, sizeof vbuf, "%u", unsigned(telem.perf_res));
            drawKnob(d, rectRailEnc(3), "RESO", vbuf, float(telem.perf_res) / 127.0f, pal::AMBER, 16.0f);
        }

        {
            static const char *NAV_LBL[6] = {"HOME", "EDIT", "FX", "SEQ", "MENU", "BACK"};
            bool nav_act[6] = {
                telem.is_home && !telem.is_menu,
                std::strstr(telem.page_title, "EDIT") != nullptr,
                std::strstr(telem.page_title, "FX") != nullptr,
                std::strstr(telem.page_title, "SEQ") != nullptr || std::strstr(telem.page_title, "STEP") != nullptr,
                telem.is_menu != 0,
                false
            };
            for (int i = 0; i < 6; ++i)
                drawButton(d, rectNavBtn(i), NAV_LBL[i], nav_act[i], (i == 4) ? pal::AMBER : pal::CYAN);
        }
        {
            static const char *LY_LBL[4] = {"ENV", "LFO", "ARP", "GLO"};
            for (int i = 0; i < 4; ++i)
                drawButton(d, rectLayerBtn(i), LY_LBL[i], std::strstr(telem.page_title, LY_LBL[i]) != nullptr, pal::CYAN);
        }
        drawButton(d, rectUtilBtn(0), "SAVE", false, pal::CYAN);
        drawButton(d, rectUtilBtn(1), "UNDO", telem.mut_undo_avail != 0, pal::AMBER);
        drawButton(d, rectUtilBtn(2), "RST", false, pal::AMBER);
        drawButton(d, rectOctBtn(0), "OCT -", telem.octave < 0, pal::CYAN);
        drawButton(d, rectOctBtn(1), "OCT +", telem.octave > 0, pal::CYAN);

        /* Center LCD Frame & Live 800x600 Firmware Screen */
        Rect cf = rectCenterFrame();
        d.fillRect(cf, pal::BG_RAIL, 8.0f);
        d.strokeRect(cf, pal::BORDER, 1.0f, 8.0f);
        Rect lcd = rectLcd();
        d.fillRect({lcd.x - 3, lcd.y - 3, lcd.w + 6, lcd.h + 6}, Color(0xFF07090Cu), 5.0f);
        d.drawBitmapBGRA(lcd, fb_bgra, 800, 600);
        d.strokeRect({lcd.x - 2, lcd.y - 2, lcd.w + 4, lcd.h + 4}, Color(0xFF283244u), 1.5f, 4.0f);

        /* Center 8-Encoder Strip */
        drawButton(d, rectStripPrev(), "<", false, pal::CYAN);
        drawButton(d, rectStripMode(), macro_strip_mode ? "MACROS 1-8 (CC 56-63)" : "PARAM 8 (LIVE ENGINE)", true, macro_strip_mode ? pal::AMBER : pal::CYAN);
        drawButton(d, rectStripNext(), ">", false, pal::CYAN);
        for (int i = 0; i < 8; ++i) {
            Rect er = rectStripEnc(i);
            if (macro_strip_mode) {
                char ml[10], mv[12];
                std::snprintf(ml, sizeof ml, "MAC %d", i + 1);
                std::snprintf(mv, sizeof mv, "%+d%%", int(telem.macros[i]));
                drawKnob(d, er, ml, mv, float(telem.macros[i] + 100) / 200.0f, pal::AMBER, 15.0f);
            } else {
                drawKnob(d, er, telem.knobs[i].label, telem.knobs[i].value,
                         float(telem.knobs[i].ratio_1000) / 1000.0f, pal::CYAN, 15.0f);
            }
        }

        /* Right Anodized Rail */
        Rect rr = rectRightRail();
        d.fillRect(rr, pal::BG_RAIL, 8.0f);
        d.strokeRect(rr, pal::BORDER, 1.0f, 8.0f);
        drawButton(d, rectEngPrev(), "< ENG", false, pal::CYAN);
        drawButton(d, rectEngName(), telem.engine_name, true, pal::CYAN);
        drawButton(d, rectEngNext(), "ENG >", false, pal::CYAN);

        for (int i = 0; i < 8; ++i) {
            char tl[8];
            std::snprintf(tl, sizeof tl, "T%d", i + 1);
            bool sel = (int(telem.active_track) == i);
            bool on  = ((telem.track_on_mask >> i) & 1u) != 0;
            Rect tr = rectTrackPill(i);
            Color br = sel ? pal::CYAN : (on ? Color(0xFF395066u) : pal::BORDER_SOFT);
            Color bg = sel ? Color(0xFF1A3242u) : (on ? pal::BG_BTN : Color(0xFF151922u));
            d.fillRect(tr, bg, 5.0f);
            d.strokeRect(tr, br, sel ? 1.6f : 1.0f, 5.0f);
            d.fillCircle(tr.x + 11, tr.y + tr.h * 0.5f, 3.0f, sel ? pal::CYAN : (on ? pal::GREEN : pal::TXT_DIM));
            d.drawText({tr.x + 12, tr.y, tr.w - 14, tr.h}, tl, sel ? pal::CYAN : (on ? pal::TXT_PRI : pal::TXT_DIM), 11.0f, TextAlign::Center, true);
        }

        drawButton(d, rectArpLatch(), "ARP LATCH", telem.arp_latch != 0, pal::CYAN, nullptr, true);
        drawButton(d, rectTapTempo(), "TAP TEMPO", false, pal::AMBER);
        drawButton(d, rectRightMutate(), "MUTATE", false, pal::AMBER);
        drawButton(d, rectRightUndo(), "UNDO MUT", telem.mut_undo_avail != 0, pal::AMBER);
        drawButton(d, rectPlayStop(), telem.playing ? "STOP" : "PLAY", telem.playing != 0, pal::GREEN, nullptr, true);
        drawButton(d, rectRec(), "REC", telem.recording != 0, pal::RED, nullptr, true);
        drawButton(d, rectRightPrst(), "PRST", preset_open, pal::CYAN);
        drawButton(d, rectPanic(), "PANIC", false, pal::RED, nullptr, true);
        drawButton(d, rectPagePrev(), "PAGE -", false, pal::CYAN);
        drawButton(d, rectPageNext(), "PAGE +", false, pal::CYAN);
        drawButton(d, rectHelpBtn(), "HELP", false, pal::CYAN);

        /* Sole WS Faceplate (NO CTRL view!) + DECK + HIDE KB */
        drawButton(d, rectWsPill(), "WS", true, pal::CYAN, "1:1", true);
        drawButton(d, rectDeckBtn(), "DECK", deck_open, pal::AMBER, "6-TAB", true);
        drawButton(d, rectHideKbBtn(), "HIDE KB", kb_hidden, pal::CYAN, kb_hidden ? "HIDDEN" : "SHOWN", true);

        for (int i = 0; i < 6; ++i) {
            bool act = (int(telem.mut_sect) == i);
            drawButton(d, rectMutSectPill(i), fl_daw_mut_sect_name(uint32_t(i)), act, pal::AMBER);
        }
        drawButton(d, rectMutWildPill(), telem.mut_wild ? "MUTATE MODE: WILD" : "MUTATE MODE: SMART",
                   telem.mut_wild != 0, pal::AMBER);

        /* Bottom Hardware Strip: Pitch Wheel + Mod Wheel + 4x4 Pads + Keyboard */
        renderWheel(d, rectPitchWheel(), "PB", float(pitch_bend) / 16383.0f, true, pal::CYAN);
        renderWheel(d, rectModWheel(), "MOD", float(mod_wheel) / 127.0f, false, pal::AMBER);
        renderPads(d);
        renderKeyboard(d);

        /* Overlays */
        if (mut_cfg_open && !deck_open && !preset_open) renderMutatePopover(d);
        if (deck_open) renderStudioDeck(d);
        if (preset_open) renderPresetBrowser(d);
    }

    void renderWheel(IGuiDraw &d, Rect r, const char *lbl, float norm01, bool bipolar, Color acc) const {
        d.fillRect(r, pal::BG_RAIL, 7.0f);
        d.strokeRect(r, pal::BORDER, 1.0f, 7.0f);
        Rect slot{r.x + 12, r.y + 12, r.w - 24, r.h - 44};
        d.fillRect(slot, pal::BG_SLOT, 5.0f);
        d.strokeRect(slot, pal::BORDER_SOFT, 1.0f, 5.0f);
        if (bipolar) {
            float midY = slot.y + slot.h * 0.5f;
            d.drawLine(slot.x + 4, midY, slot.x + slot.w - 4, midY, pal::TXT_DIM, 1.0f);
        }
        float thumbY = slot.y + 10.0f + (1.0f - std::clamp(norm01, 0.0f, 1.0f)) * (slot.h - 20.0f);
        Rect thumb{slot.x + 3, thumbY - 9.0f, slot.w - 6, 18.0f};
        d.fillRect(thumb, Color(0xFF232C3Bu), 4.0f);
        d.strokeRect(thumb, acc, 1.4f, 4.0f);
        d.drawLine(thumb.x + 4, thumbY, thumb.x + thumb.w - 4, thumbY, acc, 2.2f);
        char vb[16];
        if (bipolar)
            std::snprintf(vb, sizeof vb, "%s %+d", lbl, int(pitch_bend) - 8192);
        else
            std::snprintf(vb, sizeof vb, "%s %d", lbl, int(mod_wheel));
        d.drawText({r.x, r.y + r.h - 24.0f, r.w, 20.0f}, vb, acc, 9.5f, TextAlign::Center, true);
    }

    void renderPads(IGuiDraw &d) const {
        Rect b = rectPadBox();
        d.fillRect(b, pal::BG_RAIL, 8.0f);
        d.strokeRect(b, pal::BORDER, 1.0f, 8.0f);
        static const char *MODES[4] = {"TRIG", "CHORD", "SCENE", "FX"};
        for (int m = 0; m < 4; ++m)
            drawButton(d, rectPadModeBtn(m), MODES[m], pad_mode == m, pal::CYAN);

        static const char *NOTE_NM[12] = {"C","C#","D","D#","E","F","F#","G","G#","A","A#","B"};
        static const char *CHORD_NM[16] = {"Imaj","iimin","iiimin","IVmaj","Vmaj","vimin","viidim","Imaj7",
                                           "iim7","iiim7","IVmaj7","V7","vim7","sus4","pow5","oct"};
        static const char *SCENE_NM[16] = {"TRK 1","TRK 2","TRK 3","TRK 4","TRK 5","TRK 6","TRK 7","TRK 8",
                                           "PLAY","REC","MUTATE","PANIC","PRST-","PRST+","PRST-","PRST+"};
        static const char *FX_NM[16] = {"MAC 1","MAC 2","MAC 3","MAC 4","MAC 5","MAC 6","MAC 7","MAC 8",
                                        "DIST","CHOR","DLY","REV","INS","MIX","SLC","DEPTH"};
        static const uint32_t PAD_COLS[4] = {0xFF2ED9FFu, 0xFFA855F7u, 0xFF2FE87Au, 0xFFFF8833u};
        for (int i = 0; i < 16; ++i) {
            Rect pr = rectPad(i);
            bool hit = (active_pad == i);
            Color led(PAD_COLS[i / 4]);
            d.fillRect(pr, hit ? Color(0xFF263B4Du) : Color(0xFF1A202Cu), 5.0f);
            d.strokeRect(pr, hit ? led : pal::BORDER, hit ? 1.5f : 1.0f, 5.0f);
            d.fillRect({pr.x + 8, pr.y + pr.h - 5, pr.w - 16, 2.5f}, led, 1.0f);
            char lbl[16];
            if (pad_mode == 0) {
                int n = 48 + int(telem.octave) * 12 + i;
                std::snprintf(lbl, sizeof lbl, "%s%d", NOTE_NM[((n % 12) + 12) % 12], (n / 12) - 1);
            } else if (pad_mode == 1) {
                std::snprintf(lbl, sizeof lbl, "%s", CHORD_NM[i]);
            } else if (pad_mode == 2) {
                std::snprintf(lbl, sizeof lbl, "%s", SCENE_NM[i]);
            } else {
                std::snprintf(lbl, sizeof lbl, "%s", FX_NM[i]);
            }
            d.drawText({pr.x + 2, pr.y + 4, pr.w - 4, pr.h - 10}, lbl, hit ? led : pal::TXT_PRI, 10.5f, TextAlign::Center, true);
        }
    }

    void renderKeyboard(IGuiDraw &d) const {
        if (kb_hidden) {
            Rect panel{784, 644, 562, 218};
            d.fillRect(panel, pal::BG_RAIL, 8.0f);
            d.strokeRect(panel, pal::BORDER_SOFT, 1.0f, 8.0f);
            d.drawText(panel, "KEYBOARD HIDDEN — CLICK [HIDE KB] TO SHOW", pal::TXT_DIM, 12.0f, TextAlign::Center, true);
            return;
        }
        Rect kp = rectKbPanel();
        d.fillRect(kp, pal::BG_RAIL, 8.0f);
        d.strokeRect(kp, pal::BORDER, 1.0f, 8.0f);
        char range_lbl[48];
        std::snprintf(range_lbl, sizeof range_lbl, "F%d – G%d  ·  OCT %+d  ·  PLAYABLE",
                      3 + int(telem.octave), 5 + int(telem.octave), int(telem.octave));
        d.drawText({kp.x + 14, kp.y + 6, 360, 22}, range_lbl, pal::TXT_SEC, 10.5f, TextAlign::Left, true);
        drawButton(d, rectKbHoldBtn(), "HOLD", kb_hold != 0, pal::AMBER);

        /* White keys first, then black keys */
        for (const auto &k : keys) {
            if (k.is_black) continue;
            bool dn = (active_key == k.key_idx);
            d.fillRect(k.r, dn ? pal::KEY_WHITE_DN : pal::KEY_WHITE, 4.0f);
            d.strokeRect(k.r, Color(0xFF8B93A1u), 1.0f, 4.0f);
            if (k.key_idx == 0 || k.key_idx == 7 || k.key_idx == 12 || k.key_idx == 19 || k.key_idx == 24) {
                char kl[8];
                int oct = (53 + int(telem.octave) * 12 + k.key_idx) / 12 - 1;
                std::snprintf(kl, sizeof kl, "%s%d", (k.key_idx == 7 || k.key_idx == 19) ? "C" : "F", oct);
                d.drawText({k.r.x, k.r.y + k.r.h - 20, k.r.w, 16}, kl, Color(0xFF475569u), 9.5f, TextAlign::Center, true);
            }
        }
        for (const auto &k : keys) {
            if (!k.is_black) continue;
            bool dn = (active_key == k.key_idx);
            d.fillRect(k.r, dn ? pal::KEY_BLACK_DN : pal::KEY_BLACK, 3.0f);
            d.strokeRect(k.r, Color(0xFF334155u), 1.0f, 3.0f);
        }
    }

    void renderMutatePopover(IGuiDraw &d) const {
        Rect p = rectMutPop();
        d.fillRect(p, pal::BG_OVERLAY, 8.0f);
        d.strokeRect(p, pal::AMBER, 1.5f, 8.0f);
        d.drawText({p.x + 14, p.y + 10, p.w - 28, 22}, "MUTATE CONFIG", pal::AMBER, 12.0f, TextAlign::Left, true);
        for (int i = 0; i < 6; ++i) {
            Rect pill{p.x + 14 + (i % 2) * 118.0f, p.y + 44 + (i / 2) * 40.0f, 110.0f, 32.0f};
            drawButton(d, pill, fl_daw_mut_sect_name(uint32_t(i)), int(telem.mut_sect) == i, pal::AMBER);
        }
        drawButton(d, {p.x + 14, p.y + 174, 232, 34},
                   telem.mut_wild ? "MODE: WILD" : "MODE: SMART", telem.mut_wild != 0, pal::AMBER);
        d.drawText({p.x + 14, p.y + 218, p.w - 28, 20}, "Click section to mutate immediately", pal::TXT_DIM, 9.5f, TextAlign::Center);
    }

    void renderStudioDeck(IGuiDraw &d) {
        Rect p = rectDeckPanel();
        Color secCol = deckSectionAccent(deck_tab);
        d.fillRect({0, 0, float(FL_DAW_GUI_CANONICAL_W), float(FL_DAW_GUI_CANONICAL_H)}, Color(0xEC080A0Eu));
        d.fillRect(p, Color(0xFF0B0E13u), 10.0f);
        d.strokeRect(p, Color(0xFF222A37u), 1.2f, 10.0f);
        d.fillRect({p.x + 14.0f, p.y + 1.0f, p.w - 28.0f, 2.2f}, secCol, 1.0f);

        /* Top Signal-Flow Hardware Header */
        char hdr[96];
        std::snprintf(hdr, sizeof hdr, "DECK v5.33 · T%u %s", unsigned(telem.active_track + 1), telem.engine_name);
        drawDeckTabKey(d, rectDeckHdrTitle(), hdr, true, secCol);
        static const char *TABS[6] = {"1 · OSC", "2 · FLT", "3 · ENV", "4 · MOD", "5 · FX", "6 · SEQ"};
        for (int i = 0; i < 6; ++i)
            drawDeckTabKey(d, rectDeckTab(i), TABS[i], deck_tab == i, deckSectionAccent(i));
        drawDeckTabKey(d, rectDeckLcdSync(), deck_lcd_sync ? "LCD SYNC" : "LCD FREE", deck_lcd_sync, deckSectionAccent(4));
        for (int i = 0; i < 8; ++i) {
            char tl[8]; std::snprintf(tl, sizeof tl, "T%d", i + 1);
            drawDeckTabKey(d, rectDeckTrack(i), tl, int(telem.active_track) == i, secCol);
        }
        drawDeckTabKey(d, rectDeckClose(), "WS", true, deckSectionAccent(5));

        /* Helper for Obsidian rack bays */
        auto drawRack = [&](Rect br, const char *title, Color ac) {
            d.fillRect(br, Color(0xFF11151Cu), 8.0f);
            d.strokeRect(br, Color(0xFF222A37u), 1.0f, 8.0f);
            d.fillRect({br.x + 10, br.y + 1.5f, br.w - 20, 2.0f}, ac, 1.0f);
            d.fillRect({br.x + 1, br.y + 3, br.w - 2, 22}, Color(0xFF090C11u), 4.0f);
            d.drawText({br.x + 10, br.y + 5, br.w - 20, 18}, title, ac, 10.5f, TextAlign::Left, true);
        };

        /* Upper Left Top: Fixed Core Nav (SBC/DIY 1:1) */
        drawRack(rectDeckCoreBox(), "FIXED CORE NAV (SBC / DIY 1:1)", deckSectionAccent(0));
        char pbuf[16]; std::snprintf(pbuf, sizeof pbuf, "P %u", unsigned(telem.active_preset + 1));
        char mpct[12]; std::snprintf(mpct, sizeof mpct, "%d%%", int(telem.master_adc * 100 / 1023));
        char tbuf[12]; std::snprintf(tbuf, sizeof tbuf, "T%u", unsigned(telem.active_track + 1));
        drawKnob(d, rectDeckCoreEnc(0), "MASTER", mpct, float(telem.master_adc) / 1023.0f, deckSectionAccent(0), 17.5f);
        drawKnob(d, rectDeckCoreEnc(1), "SELECT", telem.page_title, 0.50f, deckSectionAccent(0), 17.5f);
        drawKnob(d, rectDeckCoreEnc(2), "PRESETS", pbuf, float(telem.active_preset % 32) / 31.0f, deckSectionAccent(0), 17.5f);
        drawKnob(d, rectDeckCoreEnc(3), "TRACK", tbuf, float(telem.active_track) / 7.0f, deckSectionAccent(0), 17.5f);
        static const char *CBL[4] = {"PAGE-", "PAGE+", "PRST-", "PRST+"};
        for (int i = 0; i < 4; ++i) drawDeckTabKey(d, rectDeckCoreBtn(i), CBL[i], false, deckSectionAccent(0));

        /* Upper Center Stage: Full-Bleed Live Interactive 800x600 Unleashed LCD */
        Rect cbox = rectDeckCenterBox();
        d.fillRect(cbox, Color(0xFF05070Au), 8.0f);
        d.strokeRect(cbox, secCol, 1.6f, 8.0f);
        Rect dlcd = rectDeckLcd();
        d.drawBitmapBGRA(dlcd, fb_bgra, 800, 600);

        /* Upper Wings Bank A (0..3), Bank B1 (4..7), Bank B2 (8..11) */
        static const char *BA_T[6] = {"OSC CORE BANK A", "FILTER 1 BANK A", "DAHDSR BANK A", "LFO & CHAOS BANK A", "INSERT FX BANK A", "SEQ / ARP BANK A"};
        static const char *B1_T[6] = {"UNISON & TUNE B1", "FILTER 2 BANK B1", "SLOPES & LFO B1", "MACRO & AT B1", "FX SENDS BANK B1", "ARP TIMING B1"};
        static const char *B2_T[6] = {"VOICE ALLOC B2", "TOPOLOGY B2", "ENV DEPTH B2", "SMAT QUICK B2", "MASTER BUS B2", "STEP CLOCK B2"};
        drawRack(rectDeckBankABox(), BA_T[deck_tab], secCol);
        drawRack(rectDeckBankB1Box(), B1_T[deck_tab], secCol);
        drawRack(rectDeckBankB2Box(), B2_T[deck_tab], secCol);

        uint32_t pcnt = fl_daw_deck_param_count(deck_tab);
        for (int i = 0; i < int(pcnt) && i < 12; ++i) {
            fl_daw_deck_param_t dp{};
            fl_daw_deck_get_param(core, deck_tab, uint32_t(i), &dp);
            drawKnob(d, rectDeckKnob(i, int(pcnt)), dp.label, dp.value_text, dp.norm, secCol, 22.0f);
        }
        if (pcnt <= 8) {
            for (int m = 0; m < 4; ++m) {
                char ml[10], mv[12];
                std::snprintf(ml, sizeof ml, "MAC %d", m + 1);
                std::snprintf(mv, sizeof mv, "%+d%%", int(telem.macros[m]));
                drawKnob(d, rectDeckKnob(8 + m, 12), ml, mv, float(telem.macros[m] + 100) / 200.0f, deckSectionAccent(2), 22.0f);
            }
        }

        /* Lower Row 1: Full-Width 8-Encoder Context Strip (+ Externalized LCD Utility Bar) */
        drawRack(rectDeckStripBox(), "CONTEXT ENCODER BANK · E1..E8", secCol);
        static const char *LCD_TAG[6] = {"LCD: EDIT/SRC", "LCD: FILTER", "LCD: ENV", "LCD: LFO/MOD", "LCD: FX/MIX", "LCD: SEQ/ARP"};
        drawDeckTabKey(d, {312, 521, 130, 22}, LCD_TAG[deck_tab], true, secCol);
        drawDeckTabKey(d, rectDeckLcdUtilBtn(0), "MUTATE", true, secCol);
        drawDeckTabKey(d, rectDeckLcdUtilBtn(1), "UNDO", telem.mut_undo_avail != 0, deckSectionAccent(0));
        drawDeckTabKey(d, rectDeckLcdUtilBtn(2), "RST", false, pal::RED);
        if (core && fl_daw_userdsp_is_loaded(core)) {
            char ujson[512] = {};
            if (fl_daw_userdsp_status(core, ujson, sizeof ujson)) {
                int av = 0, pv = 1;
                if (const char *ptr = std::strstr(ujson, "\"active_voices\":")) av = std::atoi(ptr + 16);
                if (const char *ptr = std::strstr(ujson, "\"poly_voices\":")) pv = std::atoi(ptr + 14);
                char uline[64];
                std::snprintf(uline, sizeof uline, "WASM · VOICES %d/%d", av, pv);
                d.drawText({692, 521, 344, 22}, uline, deckSectionAccent(0), 10.5f, TextAlign::Right, true);
            }
        } else {
            d.drawText({692, 521, 344, 22}, telem.preset_name, pal::TXT_PRI, 10.5f, TextAlign::Right, true);
        }
        static const char *SMODES[3] = {"CONTEXT", "PARAM 8", "MACROS"};
        for (int m = 0; m < 3; ++m)
            drawDeckTabKey(d, rectDeckStripMode(m), SMODES[m], deck_strip_mode == m, secCol);
        for (int i = 0; i < 8; ++i) {
            Rect sr = rectDeckStripEnc(i);
            if (deck_strip_mode == 0) {
                fl_daw_deck_param_t dp{};
                fl_daw_deck_get_param(core, deck_tab, uint32_t(i % std::max(1u, pcnt)), &dp);
                drawKnob(d, sr, dp.label, dp.value_text, dp.norm, secCol, 24.5f);
            } else if (deck_strip_mode == 1) {
                drawKnob(d, sr, telem.knobs[i].label, telem.knobs[i].value, float(telem.knobs[i].ratio_1000) / 1000.0f, pal::CYAN, 24.5f);
            } else {
                char ml[10], mv[12];
                std::snprintf(ml, sizeof ml, "MAC %d", i + 1);
                std::snprintf(mv, sizeof mv, "%+d%%", int(telem.macros[i]));
                drawKnob(d, sr, ml, mv, float(telem.macros[i] + 100) / 200.0f, pal::AMBER, 24.5f);
            }
        }

        /* Lower Row 2: Tab-Specific Hardware Console Faders / Matrix / Step Pads */
        static const char *BOT_T[6] = {
            "OSCILLATOR HARDWARE FADER BANK & QUICK ACTIONS",
            "FILTER & TONE CHANNEL FADERS & TOPOLOGY",
            "DAHDSR & LFO VERTICAL FADER BANK",
            "SMAT 40 PATCH BAY MATRIX (8 ACTIVE SLOTS)",
            "8-TRACK CONSOLE MIXER FADERS & BUS ACTIONS",
            "SMART MUTATE CONTROLS & 16 STEP / SCENE LED PADS"
        };
        drawRack(rectDeckBotBox(), BOT_T[deck_tab], secCol);
        if (deck_tab == 5) {
            drawDeckTabKey(d, rectDeckMutBtn(0), "SMART MUTATE", !telem.mut_wild, secCol);
            drawDeckTabKey(d, rectDeckMutBtn(1), "WILD MUTATE", telem.mut_wild != 0, deckSectionAccent(2));
            drawDeckTabKey(d, rectDeckMutBtn(2), "UNDO MUTATE", telem.mut_undo_avail != 0, deckSectionAccent(0));
            drawDeckTabKey(d, rectDeckMutBtn(3), "RESET SOUND (RST)", false, pal::RED);
            for (int s = 0; s < 16; ++s) {
                char sb[6]; std::snprintf(sb, sizeof sb, "%02d", s + 1);
                drawDeckTabKey(d, rectDeckSeqPad(s), sb, (s % 4) == 0, secCol);
            }
        } else if (deck_tab == 3) {
            uint32_t mcnt = fl_daw_mod_slot_count();
            for (int i = 0; i < int(mcnt) && i < 8; ++i) {
                Rect row = rectDeckModRow(i);
                fl_daw_mod_slot_t ms{}; fl_daw_mod_slot_get(core, uint32_t(i), &ms);
                d.fillRect(row, Color(0xFF0A0D12u), 5.0f);
                d.strokeRect(row, (ms.src && ms.dst && !ms.bypass) ? secCol : Color(0xFF222A37u), 1.0f, 5.0f);
                char sl[16]; std::snprintf(sl, sizeof sl, "SLOT %d", i + 1);
                d.drawText({row.x + 8, row.y + 4, 80, 26}, sl, pal::TXT_SEC, 10.5f, TextAlign::Left, true);
                drawDeckTabKey(d, {row.x + 92, row.y + 4, 150, 26}, ms.src_name, ms.src != 0, secCol);
                drawDeckTabKey(d, {row.x + 260, row.y + 4, 150, 26}, ms.dst_name, ms.dst != 0, deckSectionAccent(2));
                char ab[16]; std::snprintf(ab, sizeof ab, "%+d%%", int(ms.amt));
                drawDeckTabKey(d, {row.x + 418, row.y + 4, 118, 26}, ab, ms.amt != 0, secCol);
                drawDeckTabKey(d, {row.x + 542, row.y + 4, 88, 26}, ms.bypass ? "BYP" : "ON", !ms.bypass, deckSectionAccent(4));
            }
        } else {
            for (int f = 0; f < 8; ++f) {
                Rect kr = rectDeckBotFader(f);
                fl_daw_deck_param_t dp{};
                if (deck_tab != 4) fl_daw_deck_get_param(core, deck_tab, uint32_t(f % std::max(1u, pcnt)), &dp);
                else {
                    std::snprintf(dp.label, sizeof dp.label, "T%d", f + 1);
                    bool on = ((telem.track_on_mask >> f) & 1u) != 0;
                    dp.norm = on ? 0.78f : 0.25f;
                    std::snprintf(dp.value_text, sizeof dp.value_text, on ? "ON" : "OFF");
                }
                d.drawText({kr.x, kr.y + 2, kr.w, 18}, dp.label, pal::TXT_PRI, 10.5f, TextAlign::Center, true);
                Rect fr{kr.x + kr.w * 0.5f - 16.0f, kr.y + 24.0f, 32.0f, kr.h - 48.0f};
                d.fillRect(fr, Color(0xFF05070Au), 5.0f);
                d.strokeRect(fr, Color(0xFF222A37u), 1.0f, 5.0f);
                float fh = (fr.h - 8.0f) * std::clamp(dp.norm, 0.0f, 1.0f);
                d.fillRect({fr.x + 11, fr.y + fr.h - 4 - fh, fr.w - 22, fh}, secCol, 2.0f);
                float capY = fr.y + fr.h - 4 - fh;
                d.fillRect({fr.x + 3, capY - 5.0f, fr.w - 6, 10.0f}, Color(0xFF333D4Du), 2.5f);
                d.fillRect({fr.x + 5, capY - 1.0f, fr.w - 10, 2.0f}, secCol, 1.0f);
                d.drawText({kr.x, kr.y + kr.h - 20, kr.w, 18}, dp.value_text, secCol, 10.5f, TextAlign::Center, true);
            }
            drawDeckTabKey(d, rectDeckBotAction(0), telem.playing ? "STOP" : "PLAY", telem.playing != 0, deckSectionAccent(4));
            drawDeckTabKey(d, rectDeckBotAction(1), "PANIC (123)", false, pal::RED);
            drawDeckTabKey(d, rectDeckBotAction(2), "SMART MUTATE", !telem.mut_wild, secCol);
            drawDeckTabKey(d, rectDeckBotAction(3), "RESET (RST)", false, pal::AMBER);
        }
    }

    void renderDeckVisualizer(IGuiDraw &d, Rect vis) const {
        Color secCol = deckSectionAccent(deck_tab);
        Rect plot{vis.x + 14, vis.y + 12, (deck_tab == 5) ? 934.0f : 1252.0f, vis.h - 24};
        d.fillRect(plot, Color(0xFF05070Au), 6.0f);
        d.strokeRect(plot, Color(0xFF222A37u), 1.0f, 6.0f);
        for (int g = 1; g < 4; ++g) {
            float gy = plot.y + plot.h * (float(g) / 4.0f);
            d.drawLine(plot.x + 4, gy, plot.x + plot.w - 4, gy, Color(0xFF131924u), 1.0f);
        }
        for (int vx = 1; vx < 6; ++vx) {
            float gx = plot.x + plot.w * (float(vx) / 6.0f);
            d.drawLine(gx, plot.y + 4, gx, plot.y + plot.h - 4, Color(0xFF10151Fu), 1.0f);
        }

        if (deck_tab == 0) {
            d.drawText({plot.x + 12, plot.y + 6, 320, 18}, "PHASE OSCILLOSCOPE · 44.1kHz FLOAT32", secCol, 10.0f, TextAlign::Left, true);
            float pts[128];
            for (int i = 0; i < 64; ++i) {
                float px = plot.x + 12.0f + float(i) * (plot.w - 24.0f) / 63.0f;
                float s = telem.scope[i];
                if (std::fabs(s) < 1e-4f)
                    s = 0.30f * std::sin(float(i) * 0.25f);
                float py = plot.y + plot.h * 0.54f - std::clamp(s, -1.0f, 1.0f) * (plot.h * 0.36f);
                pts[i * 2] = px;
                pts[i * 2 + 1] = py;
            }
            d.drawPolyline(pts, 64, secCol, 2.3f);
        } else if (deck_tab == 1) {
            d.drawText({plot.x + 12, plot.y + 6, 320, 18}, "DUAL-FILTER BODE FREQUENCY RESPONSE", secCol, 10.0f, TextAlign::Left, true);
            fl_daw_deck_param_t ftype{}, tilt{}, cut{}, res{};
            fl_daw_deck_get_param(core, 1, 0, &ftype);
            fl_daw_deck_get_param(core, 1, 1, &tilt);
            fl_daw_deck_get_param(core, 1, 5, &cut);
            fl_daw_deck_get_param(core, 1, 6, &res);
            float fc = 0.15f + cut.norm * 0.72f;
            float q = 0.4f + res.norm * 2.2f;
            float pts[128];
            for (int i = 0; i < 64; ++i) {
                float f = float(i) / 63.0f;
                float dist = (f - fc) * 6.0f;
                float mag = 1.0f / (1.0f + dist * dist) * (0.45f * q) + (f < fc ? 0.65f : 0.12f);
                mag += (tilt.norm - 0.5f) * (f - 0.5f) * 0.5f;
                float py = plot.y + plot.h - 16.0f - std::clamp(mag, 0.05f, 1.0f) * (plot.h - 36.0f);
                pts[i * 2] = plot.x + 12.0f + f * (plot.w - 24.0f);
                pts[i * 2 + 1] = py;
            }
            d.drawPolyline(pts, 64, secCol, 2.4f);
        } else if (deck_tab == 2) {
            d.drawText({plot.x + 12, plot.y + 6, 320, 18}, "DAHDSR ENVELOPE & MULTI-LFO TRACE", secCol, 10.0f, TextAlign::Left, true);
            fl_daw_deck_param_t atk{}, dec{}, sus{}, rel{}, lrate{};
            fl_daw_deck_get_param(core, 2, 0, &atk);
            fl_daw_deck_get_param(core, 2, 1, &dec);
            fl_daw_deck_get_param(core, 2, 2, &sus);
            fl_daw_deck_get_param(core, 2, 3, &rel);
            fl_daw_deck_get_param(core, 2, 5, &lrate);
            float x0 = plot.x + 20.0f, y0 = plot.y + plot.h - 18.0f, h = plot.h - 46.0f, w = plot.w * 0.52f;
            float xa = x0 + 25.0f + atk.norm * w * 0.28f;
            float xd = xa + 25.0f + dec.norm * w * 0.25f;
            float xs = xd + w * 0.22f;
            float xr = xs + 25.0f + rel.norm * w * 0.22f;
            float ys = y0 - sus.norm * h;
            float envPts[10] = {x0, y0, xa, plot.y + 28.0f, xd, ys, xs, ys, xr, y0};
            d.drawPolyline(envPts, 5, secCol, 2.5f);

            float lx0 = plot.x + plot.w * 0.60f, lw = plot.w * 0.36f;
            float lfoPts[96];
            float freq = 1.0f + lrate.norm * 5.0f;
            for (int i = 0; i < 48; ++i) {
                float t = float(i) / 47.0f;
                float v = std::sin(t * 6.28318f * freq);
                lfoPts[i * 2] = lx0 + t * lw;
                lfoPts[i * 2 + 1] = plot.y + plot.h * 0.54f - v * (h * 0.36f);
            }
            d.drawPolyline(lfoPts, 48, deckSectionAccent(3), 2.1f);
        } else if (deck_tab == 3) {
            d.drawText({plot.x + 12, plot.y + 6, 320, 18}, "MODULATION MATRIX CHORD ROUTING", secCol, 10.0f, TextAlign::Left, true);
            for (int i = 0; i < 8; ++i) {
                fl_daw_mod_slot_t ms{};
                fl_daw_mod_slot_get(core, uint32_t(i), &ms);
                float sy = plot.y + 34.0f + float(i) * 16.0f;
                float dy = plot.y + 34.0f + float((i * 3 + 2) % 8) * 16.0f;
                Color lc = (ms.src && ms.dst && !ms.bypass) ? secCol : Color(0xFF202733u);
                float pts[6] = {plot.x + 80.0f, sy, plot.x + plot.w * 0.5f, (sy + dy) * 0.5f - 10.0f, plot.x + plot.w - 80.0f, dy};
                d.drawPolyline(pts, 3, lc, (ms.src && ms.dst) ? 2.2f : 1.0f);
            }
        } else if (deck_tab == 4) {
            d.drawText({plot.x + 12, plot.y + 6, 420, 18}, "STEREO LUFS BUS METERS · 4x FIR TP · DISPR / DYNEQ", secCol, 10.0f, TextAlign::Left, true);
            {
                char sbuf[40];
                drawDeckTabKey(d, {plot.x + plot.w - 368.0f, plot.y + 6.0f, 110.0f, 20.0f},
                               telem.ins_has_dispr ? "#60 DISPR ON" : "#60 DISPR", telem.ins_has_dispr != 0, pal::CYAN);
                if (telem.ins_has_dyneq)
                    std::snprintf(sbuf, sizeof sbuf, "DYNEQ %.1fdB", double(telem.dyneq_gr_db));
                else
                    std::snprintf(sbuf, sizeof sbuf, "#61 DYNEQ");
                drawDeckTabKey(d, {plot.x + plot.w - 252.0f, plot.y + 6.0f, 124.0f, 20.0f},
                               sbuf, telem.ins_has_dyneq != 0, pal::AMBER);
                std::snprintf(sbuf, sizeof sbuf, "TP4x %.1f", double(telem.true_peak_db));
                drawDeckTabKey(d, {plot.x + plot.w - 122.0f, plot.y + 6.0f, 110.0f, 20.0f},
                               sbuf, telem.true_peak_db > -1.2f, telem.true_peak_db > -1.0f ? pal::RED : pal::GREEN);
            }
            float l_db = std::clamp(telem.rms_l * 3.0f, 0.04f, 1.0f);
            float r_db = std::clamp(telem.rms_r * 3.0f, 0.04f, 1.0f);
            d.fillRect({plot.x + 30, plot.y + 54, (plot.w * 0.45f) * l_db, 24}, secCol, 3.0f);
            d.fillRect({plot.x + 30, plot.y + 92, (plot.w * 0.45f) * r_db, 24}, deckSectionAccent(0), 3.0f);
            for (int t = 0; t < 8; ++t) {
                float th = (plot.h - 48.0f) * std::pow(0.76f, float(t));
                d.fillRect({plot.x + plot.w * 0.55f + t * 62.0f, plot.y + plot.h - 16.0f - th, 28.0f, th}, deckSectionAccent(1), 2.5f);
            }
        } else {
            d.drawText({plot.x + 12, plot.y + 6, 320, 18}, "SMART MUTATE 6-AXIS RADAR & SEQUENCER", secCol, 10.0f, TextAlign::Left, true);
            float cx = plot.x + plot.w * 0.5f, cy = plot.y + plot.h * 0.56f, rad = 58.0f;
            float hex[14];
            for (int i = 0; i <= 6; ++i) {
                float a = float(i % 6) * 3.14159265f / 3.0f - 1.57079f;
                float r = rad * ((i % 6 == int(telem.mut_sect)) ? 1.0f : 0.68f);
                hex[i * 2] = cx + std::cos(a) * r;
                hex[i * 2 + 1] = cy + std::sin(a) * r;
            }
            d.drawPolyline(hex, 7, secCol, 2.4f);
            drawDeckTabKey(d, rectDeckMutBtn(0), "SMART MUTATE", !telem.mut_wild, secCol);
            drawDeckTabKey(d, rectDeckMutBtn(1), "WILD MUTATE", telem.mut_wild != 0, deckSectionAccent(2));
            drawDeckTabKey(d, rectDeckMutBtn(2), "UNDO MUTATE", telem.mut_undo_avail != 0, deckSectionAccent(0));
            drawDeckTabKey(d, rectDeckMutBtn(3), "RESET SOUND (RST)", false, pal::RED);
            if (core && fl_daw_userdsp_is_loaded(core)) {
                char ujson[512] = {};
                if (fl_daw_userdsp_status(core, ujson, sizeof ujson)) {
                    int av = 0, pv = 1;
                    if (const char *p = std::strstr(ujson, "\"active_voices\":")) av = std::atoi(p + 16);
                    if (const char *p = std::strstr(ujson, "\"poly_voices\":")) pv = std::atoi(p + 14);
                    char uline[128];
                    std::snprintf(uline, sizeof uline, "WASM · VOICES %d/%d", av, pv);
                    d.drawText({plot.x + 12, plot.y + plot.h - 24, 340, 18}, uline, deckSectionAccent(0), 10.0f, TextAlign::Left, true);
                }
            }
        }
    }

    void renderPresetBrowser(IGuiDraw &d) const {
        Rect p = rectPbPanel();
        d.fillRect({0, 0, float(FL_DAW_GUI_CANONICAL_W), float(FL_DAW_GUI_CANONICAL_H)}, Color(0xBB07090Eu));
        d.fillRect(p, Color(0xFF12161Eu), 10.0f);
        d.strokeRect(p, pal::CYAN, 1.5f, 10.0f);

        d.drawText({p.x + 24, p.y + 14, 380, 32}, "PRESET BROWSER (69 ENGINES · FULL NAMES)", pal::TXT_PRI, 13.5f, TextAlign::Left, true);
        for (int i = 0; i < 8; ++i) {
            char tl[8];
            std::snprintf(tl, sizeof tl, "T%d", i + 1);
            drawButton(d, rectPbTrack(i), tl, int(telem.active_track) == i, pal::CYAN);
        }
        drawButton(d, rectPbClose(), "CLOSE", false, pal::AMBER);

        char curBuf[96];
        std::snprintf(curBuf, sizeof curBuf, "ACTIVE: #%02u %s  ·  %s",
                      unsigned(fl_daw_engine_rank(pb_engine) + 1),
                      fl_daw_engine_name(pb_engine), telem.preset_name);
        d.drawText({p.x + 24, p.y + 60, 760, 32}, curBuf, pal::CYAN, 12.0f, TextAlign::Left, true);
        drawButton(d, rectPbPrev(), "< PREV", false, pal::CYAN);
        drawButton(d, rectPbNext(), "NEXT >", false, pal::CYAN);
        drawButton(d, rectPbInit(), "INIT", false, pal::AMBER);

        /* Column Headers */
        d.drawText({74, 154, 252, 24}, "ENGINE FAMILIES", pal::TXT_SEC, 10.5f, TextAlign::Left, true);
        d.drawText({348, 154, 310, 24}, "ENGINES", pal::TXT_SEC, 10.5f, TextAlign::Left, true);
        d.drawText({680, 154, 600, 24}, "PRESETS (32-CHAR FULL NAMES)", pal::TXT_SEC, 10.5f, TextAlign::Left, true);

        uint32_t famN = fl_daw_family_count();
        for (int i = 0; i <= int(famN) && i < 9; ++i) {
            const char *fn = (i == 0) ? "ALL FAMILIES (69)" : fl_daw_family_name(uint32_t(i - 1), 1);
            drawButton(d, rectPbFamily(i), fn, pb_family == i, pal::CYAN);
        }

        auto engs = filteredEngines();
        for (int row = 0; row < 14; ++row) {
            int idx = pb_eng_scroll + row;
            if (idx >= int(engs.size())) break;
            uint32_t eid = engs[size_t(idx)];
            char eb[48];
            std::snprintf(eb, sizeof eb, "#%02u %s (%u)",
                          unsigned(fl_daw_engine_rank(eid) + 1),
                          fl_daw_engine_name(eid),
                          unsigned(fl_daw_preset_count(eid)));
            drawButton(d, rectPbEngine(row), eb, pb_engine == eid, pal::CYAN);
        }

        uint32_t pcnt = fl_daw_preset_count(pb_engine);
        for (int row = 0; row < 14; ++row) {
            int idx = pb_prst_scroll + row;
            if (idx >= int(pcnt)) break;
            bool cur = (pb_engine == telem.active_engine && uint32_t(idx) == telem.active_preset);
            char pb[64];
            std::snprintf(pb, sizeof pb, "%02d · %s", idx + 1, fl_daw_preset_name(pb_engine, uint32_t(idx)));
            drawButton(d, rectPbPatch(row), pb, cur, pal::AMBER);
        }
    }
};

} /* namespace flgui */
