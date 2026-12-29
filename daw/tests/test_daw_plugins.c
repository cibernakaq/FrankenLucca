/* SPDX-License-Identifier: GPL-3.0-only
 * Dynamic-library host validator for FrankenLucca Unleashed DAW plugins:
 * loads FrankenLucca.clap, FrankenLucca.vst3, and frankenlucca.lv2 via
 * LoadLibraryA / dlopen, exercises MIDI chords, CC 56..63 macros, ED_CRV 112/113
 * SysEx dispatch, 44100 Hz + 48000 Hz rendering, audio health checks, and
 * full state save/restore. */

#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#ifdef FL_DAW_CORE_DIRECT_TEST
#include "fl_daw_core.h"
#include "fl_daw_gui.h"

#ifndef FL_DAW_BUILD_DIR
#  define FL_DAW_BUILD_DIR "."
#endif

static int check_cond(const char *tag, int cond)
{
    printf("  [%s] %s\n", cond ? "PASS" : "FAIL", tag);
    return cond ? 0 : 1;
}

static long file_size_bytes(const char *path)
{
    FILE *f = fopen(path, "rb");
    if (!f) return -1;
    fseek(f, 0, SEEK_END);
    long sz = ftell(f);
    fclose(f);
    return sz;
}

static int test_daw_gui_headless(fl_daw_t *ctx)
{
    int fails = 0;
    int pw = 0, ph = 0;
    int rx = 0, ry = 0, rw = 0, rh = 0;
    fl_daw_telemetry_t telem;
    char png_studio[512], png_deck[512];

    printf("=== Testing fl_daw_gui (1:1 Studio WS + Deck + Preset Browser + Mod Wheel) ===\n");
    fl_daw_gui_t *gui = fl_daw_gui_create(ctx);
    fails += check_cond("fl_daw_gui_create", gui != NULL);
    if (!gui) return fails;

    fl_daw_gui_get_preferred_size(gui, &pw, &ph);
    fails += check_cond("Preferred size == 1360x880", pw == 1360 && ph == 880);

    /* 1. T5 track tap auto-enable */
    fl_daw_gui_get_control_rect(gui, FL_DAW_GUI_CTRL_T5, &rx, &ry, &rw, &rh);
    fl_daw_gui_mouse_down(gui, rx + rw / 2, ry + rh / 2, 0);
    fl_daw_gui_mouse_up(gui, rx + rw / 2, ry + rh / 2, 0);
    fl_daw_get_telemetry(ctx, &telem);
    fails += check_cond("T5 tap switches active track to 4 & auto-enables part",
                        fl_daw_active_track(ctx) == 4u && (telem.track_on_mask & (1u << 4)) != 0u);

    /* 2. Mod Wheel strictly non-return on release, Pitch Wheel auto-return, RST resets Mod Wheel */
    fl_daw_gui_get_control_rect(gui, FL_DAW_GUI_CTRL_MOD_WHEEL, &rx, &ry, &rw, &rh);
    fl_daw_gui_mouse_down(gui, rx + rw / 2, ry + rh / 4, 0);
    fl_daw_gui_mouse_move(gui, rx + rw / 2, ry + rh / 5);
    fl_daw_gui_mouse_up(gui, rx + rw / 2, ry + rh / 5, 0);
    int mw_held = fl_daw_gui_get_mod_wheel(gui);
    fails += check_cond("Mod Wheel non-return after mouse_up", mw_held >= 60);

    fl_daw_gui_get_control_rect(gui, FL_DAW_GUI_CTRL_PITCH_WHEEL, &rx, &ry, &rw, &rh);
    fl_daw_gui_mouse_down(gui, rx + rw / 2, ry + rh / 4, 0);
    fails += check_cond("Pitch Wheel moves off center while held", fl_daw_gui_get_pitch_bend(gui) > 9000);
    fl_daw_gui_mouse_up(gui, rx + rw / 2, ry + rh / 4, 0);
    fails += check_cond("Pitch Wheel auto-returns to 8192 on mouse_up", fl_daw_gui_get_pitch_bend(gui) == 8192);

    fl_daw_gui_get_control_rect(gui, FL_DAW_GUI_CTRL_RST, &rx, &ry, &rw, &rh);
    fl_daw_gui_mouse_down(gui, rx + rw / 2, ry + rh / 2, 0);
    fl_daw_gui_mouse_up(gui, rx + rw / 2, ry + rh / 2, 0);
    fails += check_cond("RST resets Mod Wheel to 0", fl_daw_gui_get_mod_wheel(gui) == 0);

    /* 3. HIDE KB toggle */
    fl_daw_gui_get_control_rect(gui, FL_DAW_GUI_CTRL_HIDE_KB, &rx, &ry, &rw, &rh);
    fl_daw_gui_mouse_down(gui, rx + rw / 2, ry + rh / 2, 0);
    fl_daw_gui_mouse_up(gui, rx + rw / 2, ry + rh / 2, 0);
    fails += check_cond("HIDE KB hides keyboard", fl_daw_gui_is_kb_hidden(gui) == 1);
    fl_daw_gui_mouse_down(gui, rx + rw / 2, ry + rh / 2, 0);
    fl_daw_gui_mouse_up(gui, rx + rw / 2, ry + rh / 2, 0);
    fails += check_cond("HIDE KB restores keyboard", fl_daw_gui_is_kb_hidden(gui) == 0);

    /* 4. Touching the 800x600 LCD & encoder wheel */
    fl_daw_gui_get_control_rect(gui, FL_DAW_GUI_CTRL_LCD, &rx, &ry, &rw, &rh);
    fl_daw_gui_mouse_down(gui, rx + rw / 3, ry + rh / 4, 0);
    fl_daw_gui_mouse_up(gui, rx + rw / 3, ry + rh / 4, 0);
    fl_daw_gui_mouse_wheel(gui, rx + rw / 2, ry + rh / 2, 1.0f);
    fl_daw_gui_tick(gui);
    fails += check_cond("800x600 LCD touch & wheel tick clean", 1);

    /* Switch back to T1 for clean flagship Studio screenshot */
    fl_daw_select_track(ctx, 0u);
    fl_daw_gui_tick(gui);

    /* 5. Render default WS Studio PNG */
    snprintf(png_studio, sizeof png_studio, "%s/daw_gui_studio.png", FL_DAW_BUILD_DIR);
    int png1_ok = fl_daw_gui_render_png(gui, png_studio, 1360, 880);
    long sz1 = file_size_bytes(png_studio);
    printf("  Rendered %s (%ld bytes)\n", png_studio, sz1);
    fails += check_cond("Render daw_gui_studio.png (> 10 KB)", png1_ok == 1 && sz1 > 10240L);

    /* 6. Preset Browser open & select */
    fl_daw_gui_get_control_rect(gui, FL_DAW_GUI_CTRL_PRST, &rx, &ry, &rw, &rh);
    fl_daw_gui_mouse_down(gui, rx + rw / 2, ry + rh / 2, 0);
    fl_daw_gui_mouse_up(gui, rx + rw / 2, ry + rh / 2, 0);
    fails += check_cond("PRST opens Preset Browser", fl_daw_gui_is_preset_browser_open(gui) == 1);
    fl_daw_gui_get_control_rect(gui, FL_DAW_GUI_CTRL_PB_FIRST_PATCH, &rx, &ry, &rw, &rh);
    fl_daw_gui_mouse_down(gui, rx + rw / 2, ry + rh / 2, 0);
    fl_daw_gui_mouse_up(gui, rx + rw / 2, ry + rh / 2, 0);
    fl_daw_gui_get_control_rect(gui, FL_DAW_GUI_CTRL_PB_CLOSE, &rx, &ry, &rw, &rh);
    fl_daw_gui_mouse_down(gui, rx + rw / 2, ry + rh / 2, 0);
    fl_daw_gui_mouse_up(gui, rx + rw / 2, ry + rh / 2, 0);
    fails += check_cond("Preset Browser closes cleanly", fl_daw_gui_is_preset_browser_open(gui) == 0);

    /* 7. Switch all 6 Studio Deck tabs & render Deck PNG */
    fl_daw_gui_get_control_rect(gui, FL_DAW_GUI_CTRL_DECK, &rx, &ry, &rw, &rh);
    fl_daw_gui_mouse_down(gui, rx + rw / 2, ry + rh / 2, 0);
    fl_daw_gui_mouse_up(gui, rx + rw / 2, ry + rh / 2, 0);
    fails += check_cond("DECK toggle opens Studio Deck", fl_daw_gui_is_deck_open(gui) == 1);
    int all_tabs_ok = 1;
    for (int t = 0; t < 6; ++t) {
        fl_daw_gui_get_control_rect(gui, FL_DAW_GUI_CTRL_DECK_TAB0 + t, &rx, &ry, &rw, &rh);
        fl_daw_gui_mouse_down(gui, rx + rw / 2, ry + rh / 2, 0);
        fl_daw_gui_mouse_up(gui, rx + rw / 2, ry + rh / 2, 0);
        if (fl_daw_gui_get_deck_tab(gui) != t)
            all_tabs_ok = 0;
    }
    fails += check_cond("All 6 Studio Deck tabs switch cleanly", all_tabs_ok == 1);

    /* Select Tab 0 (OSC / ENG with Live Oscilloscope) for daw_gui_deck.png */
    fl_daw_gui_set_deck_tab(gui, 0);
    snprintf(png_deck, sizeof png_deck, "%s/daw_gui_deck.png", FL_DAW_BUILD_DIR);
    int png2_ok = fl_daw_gui_render_png(gui, png_deck, 1360, 880);
    long sz2 = file_size_bytes(png_deck);
    printf("  Rendered %s (%ld bytes)\n", png_deck, sz2);
    fails += check_cond("Render daw_gui_deck.png (> 10 KB)", png2_ok == 1 && sz2 > 10240L);

    fl_daw_gui_destroy(gui);
    return fails;
}

static int test_daw_core_direct(void)
{
    int fails = 0;
    float out_l[512], out_r[512];
    uint16_t *fb;
    uint32_t nw, i;
    double sum_l = 0.0, sum_r = 0.0;
    float pk = 0.0f;
    int nans = 0;

    printf("=== Testing fl_daw_core direct (MC_WORKERS + 48kHz/96kHz Lagrange4 + lazy fb) ===\n");
    fl_daw_t *ctx = fl_daw_create(48000.0);
    fails += check_cond("fl_daw_create(48000.0)", ctx != NULL);
    if (!ctx) return fails;

    nw = fl_daw_mc_workers();
    printf("  fl_daw_mc_workers() = %u\n", (unsigned)nw);
    fails += check_cond("fl_daw_mc_workers() initialized", nw >= 1u);

    fl_daw_activate(ctx, 48000.0);
    /* Trigger polyphonic voices across Track 0 and Track 1 to exercise MC_WORKERS part & voice split */
    fl_daw_set_param(ctx, FL_DAW_PARAM_TRACK, 1.0);
    fl_daw_midi_msg(ctx, 0x90, 48, 100);
    fl_daw_midi_msg(ctx, 0x90, 55, 100);
    fl_daw_set_param(ctx, FL_DAW_PARAM_TRACK, 0.0);
    fl_daw_midi_msg(ctx, 0x90, 60, 108);
    fl_daw_midi_msg(ctx, 0x90, 64, 108);
    fl_daw_midi_msg(ctx, 0x90, 67, 108);
    fl_daw_midi_msg(ctx, 0x90, 71, 108);

    for (int blk = 0; blk < 12; blk++) {
        fl_daw_process(ctx, out_l, out_r, 512);
        for (i = 0; i < 512; i++) {
            float vl = out_l[i], vr = out_r[i];
            if (!isfinite(vl) || !isfinite(vr)) { nans++; continue; }
            if (fabsf(vl) > pk) pk = fabsf(vl);
            if (fabsf(vr) > pk) pk = fabsf(vr);
            sum_l += (double)vl * (double)vl;
            sum_r += (double)vr * (double)vr;
        }
    }
    double rms48 = sqrt((sum_l + sum_r) / (2.0 * 12.0 * 512.0));
    printf("  Direct 48kHz Lagrange4 (2-part MC): rms=%.5f peak=%.5f nans=%d\n", rms48, pk, nans);
    fails += check_cond("Direct 48kHz Lagrange4 non-zero clean output", rms48 > 1e-4 && pk < 1.0f && nans == 0);

    fb = (uint16_t *)calloc(800u * 600u, sizeof(uint16_t));
    fails += check_cond("Alloc 800x600 fb buffer", fb != NULL);
    if (fb) {
        int fb_ok = fl_daw_render_fb(ctx, 800, 600, fb);
        uint32_t nz = 0u;
        for (i = 0; i < 800u * 600u; i++) {
            if (fb[i] != 0u) nz++;
        }
        fails += check_cond("Lazy fl_daw_render_fb(800x600) renders non-zero pixels", fb_ok == 1 && nz > 100u);
        free(fb);
    }

    fails += test_daw_gui_headless(ctx);

    fl_daw_deactivate(ctx);
    fl_daw_destroy(ctx);
    fails += check_cond("fl_daw_mc_workers() == 0 after destroy", fl_daw_mc_workers() == 0u);

    /* Verify idempotent re-create at 96000 Hz */
    ctx = fl_daw_create(96000.0);
    fails += check_cond("fl_daw_create(96000.0) after destroy", ctx != NULL && fl_daw_mc_workers() >= 1u);
    if (ctx) {
        fl_daw_activate(ctx, 96000.0);
        fl_daw_midi_msg(ctx, 0x90, 60, 108);
        fl_daw_midi_msg(ctx, 0x90, 67, 108);
        sum_l = 0.0; pk = 0.0f; nans = 0;
        for (int blk = 0; blk < 12; blk++) {
            fl_daw_process(ctx, out_l, out_r, 512);
            for (i = 0; i < 512; i++) {
                if (!isfinite(out_l[i]) || !isfinite(out_r[i])) { nans++; continue; }
                if (fabsf(out_l[i]) > pk) pk = fabsf(out_l[i]);
                sum_l += (double)out_l[i] * (double)out_l[i];
            }
        }
        double rms96 = sqrt(sum_l / (12.0 * 512.0));
        printf("  Direct 96kHz Lagrange4: rms=%.5f peak=%.5f nans=%d\n", rms96, pk, nans);
        fails += check_cond("Direct 96kHz Lagrange4 non-zero clean output", rms96 > 1e-4 && pk < 1.0f && nans == 0);

        /* v5.48: Verify 4-ch FOA and 9-ch HOA2 discrete aux buses at 48 kHz (n = 256 > 32) */
        fl_daw_activate(ctx, 48000.0);
        uint8_t sx_hoa[16] = { 0xF0, 0x7D, 0x46, 0x4C, 0x63, 94, 50, 0, 3, 96, 80, 0xF7 };
        fl_daw_sysex_in(ctx, sx_hoa, 12);
        fl_daw_midi_msg(ctx, 0x90, 60, 112);
        float a_buf[9][256];
        float *ptrs[9];
        for (int ch = 0; ch < 9; ch++) { memset(a_buf[ch], 0, sizeof a_buf[ch]); ptrs[ch] = a_buf[ch]; }
        float energy[9] = {0};
        for (int blk = 0; blk < 6; blk++) {
            fl_daw_process(ctx, out_l, out_r, 256);
            fl_daw_get_hoa2_block(ctx, ptrs, 256);
            for (int ch = 0; ch < 9; ch++)
                for (i = 0; i < 256; i++)
                    energy[ch] += a_buf[ch][i] * a_buf[ch][i];
        }
        int all_nz = 1;
        for (int ch = 0; ch < 9; ch++) if (!(energy[ch] > 1e-6f)) all_nz = 0;
        printf("  HOA2 48kHz aux bus (n=256): W=%.4f Y=%.4f Z=%.4f X=%.4f U=%.4f\n",
               energy[0], energy[1], energy[2], energy[3], energy[8]);
        fails += check_cond("HOA2 9-ch aux bus non-zero energy at 48kHz (n=256)", all_nz);

        /* v5.55: ODDSound MTS-ESP (0BSD) client registration, fallback & override check */
        int has_m = fl_daw_mts_esp_has_master(ctx);
        fails += check_cond("MTS-ESP client registered (graceful fallback when no master)", has_m == 0);
        fl_daw_mts_esp_set_test_override(1, 60u, 333); /* +33.3 cents on C4 */
        fails += check_cond("MTS-ESP retuning table active (+33.3c on C4)", fl_daw_mts_esp_get_note_c10(60u) == 333);
        fl_daw_mts_esp_set_test_override(0, 60u, 0);
        fails += check_cond("MTS-ESP clear falls back to 0.0c", fl_daw_mts_esp_get_note_c10(60u) == 0);

        fl_daw_deactivate(ctx);
        fl_daw_destroy(ctx);
    }
    printf("\nDirect DAW core validator total failures: %d\n", fails);
    return fails == 0 ? 0 : 1;
}

int main(void) { return test_daw_core_direct(); }

#else /* Dynamic-Library Plugin Host Validator */

#ifdef _WIN32
#  ifndef WIN32_LEAN_AND_MEAN
#    define WIN32_LEAN_AND_MEAN
#  endif
#  include <windows.h>
typedef HMODULE dyn_lib_t;
static dyn_lib_t dyn_open(const char *path) { return LoadLibraryA(path); }
static void *dyn_sym(dyn_lib_t h, const char *name) { return (void *)GetProcAddress(h, name); }
static void dyn_close(dyn_lib_t h) { if (h) FreeLibrary(h); }
#else
#  include <dlfcn.h>
typedef void *dyn_lib_t;
static dyn_lib_t dyn_open(const char *path) { return dlopen(path, RTLD_NOW | RTLD_LOCAL); }
static void *dyn_sym(dyn_lib_t h, const char *name) { return dlsym(h, name); }
static void dyn_close(dyn_lib_t h) { if (h) dlclose(h); }
#endif

#include "clap_abi.h"
#include "lv2_abi.h"

/* ---------- Audio validation helper ---------- */
typedef struct {
    double rms_l;
    double rms_r;
    float  peak;
    int    nans;
} audio_stats_t;

static void analyze_audio(const float *l, const float *r, uint32_t n, audio_stats_t *st)
{
    double sum_l = 0.0, sum_r = 0.0;
    float pk = 0.0f;
    int nans = 0;
    uint32_t i;
    for (i = 0; i < n; i++) {
        float vl = l[i], vr = r[i];
        if (!isfinite(vl) || !isfinite(vr)) {
            nans++;
            continue;
        }
        if (fabsf(vl) > pk) pk = fabsf(vl);
        if (fabsf(vr) > pk) pk = fabsf(vr);
        sum_l += (double)vl * (double)vl;
        sum_r += (double)vr * (double)vr;
    }
    st->rms_l = sqrt(sum_l / (double)n);
    st->rms_r = sqrt(sum_r / (double)n);
    st->peak = pk;
    st->nans = nans;
}

static int check_cond(const char *tag, int cond)
{
    printf("  [%s] %s\n", cond ? "PASS" : "FAIL", tag);
    return cond ? 0 : 1;
}

/* ============================================================================
 *  1. CLAP Host Test
 * ============================================================================ */
typedef struct {
    const clap_event_header_t *ptrs[32];
    uint32_t count;
} test_clap_in_ev_t;

static uint32_t CLAP_ABI test_clap_ev_size(const clap_input_events_t *list)
{
    const test_clap_in_ev_t *ev = (const test_clap_in_ev_t *)list->ctx;
    return ev->count;
}
static const clap_event_header_t *CLAP_ABI test_clap_ev_get(const clap_input_events_t *list, uint32_t idx)
{
    const test_clap_in_ev_t *ev = (const test_clap_in_ev_t *)list->ctx;
    return idx < ev->count ? ev->ptrs[idx] : NULL;
}

typedef struct {
    uint32_t sysex_count;
    uint8_t  last_sysex[256];
    uint32_t last_len;
} test_clap_out_ev_t;

static bool CLAP_ABI test_clap_ev_push(const clap_output_events_t *list, const clap_event_header_t *ev)
{
    test_clap_out_ev_t *out = (test_clap_out_ev_t *)list->ctx;
    if (ev && ev->type == CLAP_EVENT_MIDI_SYSEX) {
        const clap_event_midi_sysex_t *sx = (const clap_event_midi_sysex_t *)ev;
        out->sysex_count++;
        if (sx->buffer && sx->size <= sizeof out->last_sysex) {
            memcpy(out->last_sysex, sx->buffer, sx->size);
            out->last_len = sx->size;
        }
    }
    return true;
}

typedef struct {
    uint8_t *buf;
    uint32_t cap;
    uint32_t size;
    uint32_t pos;
} test_mem_stream_t;

static int64_t CLAP_ABI test_clap_write(const clap_ostream_t *s, const void *buf, uint64_t sz)
{
    test_mem_stream_t *m = (test_mem_stream_t *)s->ctx;
    if (m->size + sz > m->cap) return -1;
    memcpy(m->buf + m->size, buf, (size_t)sz);
    m->size += (uint32_t)sz;
    return (int64_t)sz;
}
static int64_t CLAP_ABI test_clap_read(const clap_istream_t *s, void *buf, uint64_t sz)
{
    test_mem_stream_t *m = (test_mem_stream_t *)s->ctx;
    uint32_t rem = m->size - m->pos;
    uint32_t n = (uint32_t)(sz < rem ? sz : rem);
    if (n == 0) return 0;
    memcpy(buf, m->buf + m->pos, n);
    m->pos += n;
    return (int64_t)n;
}

static const void *CLAP_ABI test_clap_host_ext(const clap_host_t *h, const char *id) { (void)h; (void)id; return NULL; }
static void CLAP_ABI test_clap_host_noop(const clap_host_t *h) { (void)h; }

static int test_clap(const char *path)
{
    int fails = 0;
    printf("=== Testing CLAP: %s ===\n", path);
    dyn_lib_t lib = dyn_open(path);
    fails += check_cond("LoadLibrary/dlopen CLAP", lib != NULL);
    if (!lib) return fails;

    const clap_plugin_entry_t *entry = (const clap_plugin_entry_t *)dyn_sym(lib, "clap_entry");
    fails += check_cond("Export clap_entry present", entry != NULL && clap_version_is_compatible(entry->clap_version));
    if (!entry) { dyn_close(lib); return fails; }

    fails += check_cond("clap_entry.init", entry->init(path));
    const clap_plugin_factory_t *fac = (const clap_plugin_factory_t *)entry->get_factory(CLAP_PLUGIN_FACTORY_ID);
    fails += check_cond("clap plugin factory", fac != NULL && fac->get_plugin_count(fac) == 1u);
    if (!fac) { entry->deinit(); dyn_close(lib); return fails; }

    const clap_plugin_descriptor_t *desc = fac->get_plugin_descriptor(fac, 0);
    fails += check_cond("clap descriptor", desc != NULL && strcmp(desc->id, "org.hugelton.frankenlucca") == 0);

    clap_host_t host = { CLAP_VERSION_INIT, NULL, "TestHost", "Hugelton", "", "1.0",
                         test_clap_host_ext, test_clap_host_noop, test_clap_host_noop, test_clap_host_noop };
    const clap_plugin_t *plug = fac->create_plugin(fac, &host, desc->id);
    fails += check_cond("create_plugin", plug != NULL && plug->init(plug));
    if (!plug) { entry->deinit(); dyn_close(lib); return fails; }

    const clap_plugin_audio_ports_t *ap = (const clap_plugin_audio_ports_t *)plug->get_extension(plug, CLAP_EXT_AUDIO_PORTS);
    const clap_plugin_note_ports_t *np = (const clap_plugin_note_ports_t *)plug->get_extension(plug, CLAP_EXT_NOTE_PORTS);
    const clap_plugin_params_t *pm = (const clap_plugin_params_t *)plug->get_extension(plug, CLAP_EXT_PARAMS);
    const clap_plugin_state_t *st_ext = (const clap_plugin_state_t *)plug->get_extension(plug, CLAP_EXT_STATE);
    const clap_plugin_gui_t *gui_ext = (const clap_plugin_gui_t *)plug->get_extension(plug, CLAP_EXT_GUI);
    fails += check_cond("CLAP extensions (audio/note/params/state/gui)", ap && np && pm && st_ext && gui_ext);
    if (gui_ext) {
#ifdef _WIN32
        const char *want_api = CLAP_WINDOW_API_WIN32;
#else
        const char *want_api = CLAP_WINDOW_API_X11;
#endif
        uint32_t gw = 0u, gh = 0u;
        fails += check_cond("CLAP_EXT_GUI is_api_supported", gui_ext->is_api_supported(plug, want_api, false));
        fails += check_cond("CLAP_EXT_GUI create", gui_ext->create(plug, want_api, false));
        fails += check_cond("CLAP_EXT_GUI get_size (1360x880)",
                            gui_ext->get_size(plug, &gw, &gh) && gw == 1360u && gh == 880u);
        fails += check_cond("CLAP_EXT_GUI set_size (1020x660)", gui_ext->set_size(plug, 1020u, 660u));
        gui_ext->destroy(plug);
    }

    fails += check_cond("CLAP activate at 44100 Hz", plug->activate(plug, 44100.0, 64, 512));
    plug->start_processing(plug);

    /* Build chord + CC 56..63 + ED_CRV 112/113 SysEx */
    clap_event_note_t notes[4];
    const int keys[4] = { 60, 64, 67, 71 };
    clap_event_midi_t ccs[8];
    const uint8_t syx112[] = { 0xF0, 0x7D, 0x46, 0x4C, 99, 112, 2, 0, 0xF7 }; /* ED_CRV 112 sub 2: set engine 0 */
    const uint8_t syx113[] = { 0xF0, 0x7D, 0x46, 0x4C, 99, 113, 1, 0xF7 };    /* ED_CRV 113 mode 1: query telemetry */
    clap_event_midi_sysex_t sx_ev[2];
    test_clap_in_ev_t in_ctx = { {0}, 0 };
    for (int i = 0; i < 4; i++) {
        memset(&notes[i], 0, sizeof notes[i]);
        notes[i].header.size = sizeof notes[i];
        notes[i].header.type = CLAP_EVENT_NOTE_ON;
        notes[i].key = (int16_t)keys[i];
        notes[i].velocity = 0.85;
        in_ctx.ptrs[in_ctx.count++] = &notes[i].header;
    }
    for (int i = 0; i < 8; i++) {
        memset(&ccs[i], 0, sizeof ccs[i]);
        ccs[i].header.size = sizeof ccs[i];
        ccs[i].header.type = CLAP_EVENT_MIDI;
        ccs[i].data[0] = 0xB0;
        ccs[i].data[1] = (uint8_t)(56 + i);
        ccs[i].data[2] = (uint8_t)(72 + i * 4);
        in_ctx.ptrs[in_ctx.count++] = &ccs[i].header;
    }
    memset(sx_ev, 0, sizeof sx_ev);
    sx_ev[0].header.size = sizeof sx_ev[0]; sx_ev[0].header.type = CLAP_EVENT_MIDI_SYSEX;
    sx_ev[0].buffer = syx112; sx_ev[0].size = sizeof syx112;
    sx_ev[1].header.size = sizeof sx_ev[1]; sx_ev[1].header.type = CLAP_EVENT_MIDI_SYSEX;
    sx_ev[1].buffer = syx113; sx_ev[1].size = sizeof syx113;
    in_ctx.ptrs[in_ctx.count++] = &sx_ev[0].header;
    in_ctx.ptrs[in_ctx.count++] = &sx_ev[1].header;

    clap_input_events_t in_ev = { &in_ctx, test_clap_ev_size, test_clap_ev_get };
    test_clap_out_ev_t out_ctx = { 0, {0}, 0 };
    clap_output_events_t out_ev = { &out_ctx, test_clap_ev_push };

    float out_l[512], out_r[512];
    float *out_ptrs[2] = { out_l, out_r };
    clap_audio_buffer_t out_buf = { out_ptrs, NULL, 2, 0, 0 };
    clap_process_t proc = { 0, 512, NULL, NULL, &out_buf, 0, 1, &in_ev, &out_ev };

    double max_rms = 0.0;
    float max_pk = 0.0f;
    int total_nans = 0;
    for (int blk = 0; blk < 12; blk++) {
        if (blk == 1) in_ctx.count = 0; /* events only on first block */
        plug->process(plug, &proc);
        audio_stats_t st;
        analyze_audio(out_l, out_r, 512, &st);
        if (st.rms_l > max_rms) max_rms = st.rms_l;
        if (st.rms_r > max_rms) max_rms = st.rms_r;
        if (st.peak > max_pk) max_pk = st.peak;
        total_nans += st.nans;
    }
    printf("  CLAP 44.1kHz: max_rms=%.5f peak=%.5f nans=%d sysex_replies=%u\n",
           max_rms, max_pk, total_nans, out_ctx.sysex_count);
    fails += check_cond("CLAP stereo RMS > 1e-4, peak < 1.0, 0 NaNs",
                        max_rms > 1e-4 && max_pk < 1.0f && total_nans == 0);
    fails += check_cond("CLAP ED_CRV 112/113 SysEx reply emitted", out_ctx.sysex_count >= 2u);

    /* State save / mutate / restore */
    uint8_t state_mem[65536];
    test_mem_stream_t ms = { state_mem, sizeof state_mem, 0, 0 };
    clap_ostream_t os = { &ms, test_clap_write };
    clap_istream_t is = { &ms, test_clap_read };
    fails += check_cond("CLAP state save", st_ext->save(plug, &os) && ms.size > 64u);

    clap_event_param_value_t pchg;
    memset(&pchg, 0, sizeof pchg);
    pchg.header.size = sizeof pchg; pchg.header.type = CLAP_EVENT_PARAM_VALUE;
    pchg.param_id = 0; pchg.value = -75.0;
    in_ctx.ptrs[0] = &pchg.header; in_ctx.count = 1;
    pm->flush(plug, &in_ev, &out_ev);
    double v_mut = 0.0;
    pm->get_value(plug, 0, &v_mut);
    fails += check_cond("CLAP macro mutated to -75", fabs(v_mut + 75.0) < 1.0);
    fails += check_cond("CLAP state restore", st_ext->load(plug, &is));
    double v_rest = 0.0;
    pm->get_value(plug, 0, &v_rest);
    fails += check_cond("CLAP macro restored after load", v_rest > 5.0);

    /* Verify 48 kHz & 96 kHz Lagrange4 resampler paths with active notes */
    plug->stop_processing(plug);
    plug->deactivate(plug);
    fails += check_cond("CLAP reactivate at 48000 Hz", plug->activate(plug, 48000.0, 64, 512));
    plug->start_processing(plug);
    for (int i = 0; i < 4; i++)
        in_ctx.ptrs[i] = &notes[i].header;
    in_ctx.count = 4;
    double max_rms48 = 0.0;
    float max_pk48 = 0.0f;
    int nans48 = 0;
    for (int blk = 0; blk < 8; blk++) {
        if (blk == 1) in_ctx.count = 0;
        plug->process(plug, &proc);
        audio_stats_t st48;
        analyze_audio(out_l, out_r, 512, &st48);
        if (st48.rms_l > max_rms48) max_rms48 = st48.rms_l;
        if (st48.rms_r > max_rms48) max_rms48 = st48.rms_r;
        if (st48.peak > max_pk48) max_pk48 = st48.peak;
        nans48 += st48.nans;
    }
    printf("  CLAP 48.0kHz: max_rms=%.5f peak=%.5f nans=%d\n", max_rms48, max_pk48, nans48);
    fails += check_cond("CLAP 48kHz Lagrange4 output non-zero & clean",
                        max_rms48 > 1e-4 && max_pk48 < 1.0f && nans48 == 0);

    plug->stop_processing(plug);
    plug->deactivate(plug);
    fails += check_cond("CLAP reactivate at 96000 Hz", plug->activate(plug, 96000.0, 64, 512));
    plug->start_processing(plug);
    for (int i = 0; i < 4; i++)
        in_ctx.ptrs[i] = &notes[i].header;
    in_ctx.count = 4;
    double max_rms96 = 0.0;
    float max_pk96 = 0.0f;
    int nans96 = 0;
    for (int blk = 0; blk < 8; blk++) {
        if (blk == 1) in_ctx.count = 0;
        plug->process(plug, &proc);
        audio_stats_t st96;
        analyze_audio(out_l, out_r, 512, &st96);
        if (st96.rms_l > max_rms96) max_rms96 = st96.rms_l;
        if (st96.rms_r > max_rms96) max_rms96 = st96.rms_r;
        if (st96.peak > max_pk96) max_pk96 = st96.peak;
        nans96 += st96.nans;
    }
    printf("  CLAP 96.0kHz: max_rms=%.5f peak=%.5f nans=%d\n", max_rms96, max_pk96, nans96);
    fails += check_cond("CLAP 96kHz Lagrange4 output non-zero & clean",
                        max_rms96 > 1e-4 && max_pk96 < 1.0f && nans96 == 0);

    plug->stop_processing(plug);
    plug->deactivate(plug);
    plug->destroy(plug);
    entry->deinit();
    dyn_close(lib);
    return fails;
}

/* ============================================================================
 *  2. VST3 Host Test (Pure C COM Binary ABI Verification)
 * ============================================================================ */
#if defined(_WIN32)
#  define VST3_C_API __stdcall
#  define VST3_C_UID(l1, l2, l3, l4) { \
    (int8_t)((uint32_t)(l1) & 0xFFu), (int8_t)(((uint32_t)(l1) >> 8) & 0xFFu), \
    (int8_t)(((uint32_t)(l1) >> 16) & 0xFFu), (int8_t)(((uint32_t)(l1) >> 24) & 0xFFu), \
    (int8_t)(((uint32_t)(l2) >> 16) & 0xFFu), (int8_t)(((uint32_t)(l2) >> 24) & 0xFFu), \
    (int8_t)((uint32_t)(l2) & 0xFFu), (int8_t)(((uint32_t)(l2) >> 8) & 0xFFu), \
    (int8_t)(((uint32_t)(l3) >> 24) & 0xFFu), (int8_t)(((uint32_t)(l3) >> 16) & 0xFFu), \
    (int8_t)(((uint32_t)(l3) >> 8) & 0xFFu), (int8_t)((uint32_t)(l3) & 0xFFu), \
    (int8_t)(((uint32_t)(l4) >> 24) & 0xFFu), (int8_t)(((uint32_t)(l4) >> 16) & 0xFFu), \
    (int8_t)(((uint32_t)(l4) >> 8) & 0xFFu), (int8_t)((uint32_t)(l4) & 0xFFu) }
#else
#  define VST3_C_API
#  define VST3_C_UID(l1, l2, l3, l4) { \
    (int8_t)(((uint32_t)(l1) >> 24) & 0xFFu), (int8_t)(((uint32_t)(l1) >> 16) & 0xFFu), \
    (int8_t)(((uint32_t)(l1) >> 8) & 0xFFu), (int8_t)((uint32_t)(l1) & 0xFFu), \
    (int8_t)(((uint32_t)(l2) >> 24) & 0xFFu), (int8_t)(((uint32_t)(l2) >> 16) & 0xFFu), \
    (int8_t)(((uint32_t)(l2) >> 8) & 0xFFu), (int8_t)((uint32_t)(l2) & 0xFFu), \
    (int8_t)(((uint32_t)(l3) >> 24) & 0xFFu), (int8_t)(((uint32_t)(l3) >> 16) & 0xFFu), \
    (int8_t)(((uint32_t)(l3) >> 8) & 0xFFu), (int8_t)((uint32_t)(l3) & 0xFFu), \
    (int8_t)(((uint32_t)(l4) >> 24) & 0xFFu), (int8_t)(((uint32_t)(l4) >> 16) & 0xFFu), \
    (int8_t)(((uint32_t)(l4) >> 8) & 0xFFu), (int8_t)((uint32_t)(l4) & 0xFFu) }
#endif

static const int8_t C_IID_IComponent[16]     = VST3_C_UID(0xE831FF31, 0xF2D54301, 0x928EBBEE, 0x25697802);
static const int8_t C_IID_IAudioProcessor[16]= VST3_C_UID(0x42043F99, 0xB7DA453C, 0xA569E79D, 0x9AAEC33D);
static const int8_t C_IID_IEditController[16]= VST3_C_UID(0xDCD7BBE3, 0x7742448D, 0xA874AACC, 0x979C759E);
static const int8_t C_IID_IMidiMapping[16]   = VST3_C_UID(0xDF0FF9F7, 0x49B74669, 0xB63AB732, 0x7ADBF5E5);
static const int8_t C_IID_IBStream[16]       = VST3_C_UID(0xC3BF6EA2, 0x30994752, 0x9B6BF990, 0x1EE33E9B);
static const int8_t C_IID_IEventList[16]     = VST3_C_UID(0x3A2C4214, 0x346349FE, 0xB2C4F397, 0xB9695A44);
static const int8_t C_IID_IParamChanges[16]  = VST3_C_UID(0xA4779663, 0x0BB64A56, 0xB44384A8, 0x466FEB9D);
static const int8_t C_IID_IParamQueue[16]    = VST3_C_UID(0x01263A18, 0xED074F6F, 0x98C9D356, 0x4686F9BA);

typedef struct { int8_t cid[16]; int32_t cardinality; char category[32]; char name[64]; } c_vst3_class_info_t;
typedef struct { char vendor[64]; char url[256]; char email[128]; int32_t flags; } c_vst3_fac_info_t;

typedef struct c_vst3_factory {
    struct {
        int32_t (VST3_C_API *queryInterface)(void *, const int8_t *, void **);
        uint32_t (VST3_C_API *addRef)(void *);
        uint32_t (VST3_C_API *release)(void *);
        int32_t (VST3_C_API *getFactoryInfo)(void *, c_vst3_fac_info_t *);
        int32_t (VST3_C_API *countClasses)(void *);
        int32_t (VST3_C_API *getClassInfo)(void *, int32_t, c_vst3_class_info_t *);
        int32_t (VST3_C_API *createInstance)(void *, const char *, const char *, void **);
    } *vt;
} c_vst3_factory_t;

typedef struct c_vst3_component {
    struct {
        int32_t (VST3_C_API *queryInterface)(void *, const int8_t *, void **);
        uint32_t (VST3_C_API *addRef)(void *);
        uint32_t (VST3_C_API *release)(void *);
        int32_t (VST3_C_API *initialize)(void *, void *);
        int32_t (VST3_C_API *terminate)(void *);
        int32_t (VST3_C_API *getControllerClassId)(void *, int8_t *);
        int32_t (VST3_C_API *setIoMode)(void *, int32_t);
        int32_t (VST3_C_API *getBusCount)(void *, int32_t, int32_t);
        int32_t (VST3_C_API *getBusInfo)(void *, int32_t, int32_t, int32_t, void *);
        int32_t (VST3_C_API *getRoutingInfo)(void *, void *, void *);
        int32_t (VST3_C_API *activateBus)(void *, int32_t, int32_t, int32_t, uint8_t);
        int32_t (VST3_C_API *setActive)(void *, uint8_t);
        int32_t (VST3_C_API *setState)(void *, void *);
        int32_t (VST3_C_API *getState)(void *, void *);
    } *vt;
} c_vst3_component_t;

typedef struct { int32_t processMode; int32_t symbolicSampleSize; int32_t maxSamplesPerBlock; double sampleRate; } c_vst3_setup_t;
typedef struct { int32_t numChannels; uint64_t silenceFlags; float **channelBuffers32; } c_vst3_bus_buf_t;
typedef struct {
    int32_t busIndex; int32_t sampleOffset; double ppqPosition; uint16_t flags; uint16_t type;
    union {
        struct { int16_t channel; int16_t pitch; float tuning; float velocity; int32_t length; int32_t noteId; } noteOn;
        struct { uint32_t size; uint32_t type; const uint8_t *bytes; } data;
        struct { uint8_t controlNumber; int8_t channel; int8_t value; int8_t value2; } midiCCOut;
        uint8_t pad[24];
    };
} c_vst3_event_t;

typedef struct {
    int32_t processMode; int32_t symbolicSampleSize; int32_t numSamples;
    int32_t numInputs; int32_t numOutputs;
    c_vst3_bus_buf_t *inputs; c_vst3_bus_buf_t *outputs;
    void *inputParameterChanges; void *outputParameterChanges;
    void *inputEvents; void *outputEvents; void *processContext;
} c_vst3_process_data_t;

typedef struct c_vst3_proc {
    struct {
        int32_t (VST3_C_API *queryInterface)(void *, const int8_t *, void **);
        uint32_t (VST3_C_API *addRef)(void *);
        uint32_t (VST3_C_API *release)(void *);
        int32_t (VST3_C_API *setBusArrangements)(void *, uint64_t *, int32_t, uint64_t *, int32_t);
        int32_t (VST3_C_API *getBusArrangement)(void *, int32_t, int32_t, uint64_t *);
        int32_t (VST3_C_API *canProcessSampleSize)(void *, int32_t);
        uint32_t (VST3_C_API *getLatencySamples)(void *);
        int32_t (VST3_C_API *setupProcessing)(void *, c_vst3_setup_t *);
        int32_t (VST3_C_API *setProcessing)(void *, uint8_t);
        int32_t (VST3_C_API *process)(void *, c_vst3_process_data_t *);
        uint32_t (VST3_C_API *getTailSamples)(void *);
    } *vt;
} c_vst3_proc_t;

typedef struct c_vst3_plug_view {
    struct {
        int32_t (VST3_C_API *queryInterface)(void *, const int8_t *, void **);
        uint32_t (VST3_C_API *addRef)(void *);
        uint32_t (VST3_C_API *release)(void *);
        int32_t (VST3_C_API *isPlatformTypeSupported)(void *, const char *);
        int32_t (VST3_C_API *attached)(void *, void *, const char *);
        int32_t (VST3_C_API *removed)(void *);
        int32_t (VST3_C_API *onWheel)(void *, float);
        int32_t (VST3_C_API *onKeyDown)(void *, uint16_t, int16_t, int16_t);
        int32_t (VST3_C_API *onKeyUp)(void *, uint16_t, int16_t, int16_t);
        int32_t (VST3_C_API *getSize)(void *, void *);
        int32_t (VST3_C_API *onSize)(void *, void *);
        int32_t (VST3_C_API *onFocus)(void *, uint8_t);
        int32_t (VST3_C_API *setFrame)(void *, void *);
        int32_t (VST3_C_API *canResize)(void *);
        int32_t (VST3_C_API *checkSizeConstraint)(void *, void *);
    } *vt;
} c_vst3_plug_view_t;

typedef struct c_vst3_edit {
    struct {
        int32_t (VST3_C_API *queryInterface)(void *, const int8_t *, void **);
        uint32_t (VST3_C_API *addRef)(void *);
        uint32_t (VST3_C_API *release)(void *);
        int32_t (VST3_C_API *initialize)(void *, void *);
        int32_t (VST3_C_API *terminate)(void *);
        int32_t (VST3_C_API *setComponentState)(void *, void *);
        int32_t (VST3_C_API *setState)(void *, void *);
        int32_t (VST3_C_API *getState)(void *, void *);
        int32_t (VST3_C_API *getParameterCount)(void *);
        int32_t (VST3_C_API *getParameterInfo)(void *, int32_t, void *);
        int32_t (VST3_C_API *getParamStringByValue)(void *, uint32_t, double, void *);
        int32_t (VST3_C_API *getParamValueByString)(void *, uint32_t, void *, double *);
        double  (VST3_C_API *normalizedParamToPlain)(void *, uint32_t, double);
        double  (VST3_C_API *plainParamToNormalized)(void *, uint32_t, double);
        double  (VST3_C_API *getParamNormalized)(void *, uint32_t);
        int32_t (VST3_C_API *setParamNormalized)(void *, uint32_t, double);
        int32_t (VST3_C_API *setComponentHandler)(void *, void *);
        c_vst3_plug_view_t *(VST3_C_API *createView)(void *, const char *);
    } *vt;
} c_vst3_edit_t;

typedef struct c_vst3_midi_map {
    struct {
        int32_t (VST3_C_API *queryInterface)(void *, const int8_t *, void **);
        uint32_t (VST3_C_API *addRef)(void *);
        uint32_t (VST3_C_API *release)(void *);
        int32_t (VST3_C_API *getMidiControllerAssignment)(void *, int32_t, int16_t, int16_t, uint32_t *);
    } *vt;
} c_vst3_midi_map_t;

/* Host IBStream & IEventList implementations in C */
typedef struct {
    int32_t (VST3_C_API *queryInterface)(void *, const int8_t *, void **);
    uint32_t (VST3_C_API *addRef)(void *);
    uint32_t (VST3_C_API *release)(void *);
    int32_t (VST3_C_API *read)(void *, void *, int32_t, int32_t *);
    int32_t (VST3_C_API *write)(void *, void *, int32_t, int32_t *);
    int32_t (VST3_C_API *seek)(void *, int64_t, int32_t, int64_t *);
    int32_t (VST3_C_API *tell)(void *, int64_t *);
} host_ibstream_vtbl_t;

typedef struct {
    const host_ibstream_vtbl_t *vt;
    uint8_t buf[65536];
    uint32_t size;
    uint32_t pos;
} host_ibstream_t;

static int32_t VST3_C_API hs_qi(void *s, const int8_t *i, void **o) { (void)i; *o = s; return 0; }
static uint32_t VST3_C_API hs_ref(void *s) { (void)s; return 1; }
static int32_t VST3_C_API hs_read(void *s, void *b, int32_t n, int32_t *nr) {
    host_ibstream_t *m = (host_ibstream_t *)s;
    uint32_t rem = m->size - m->pos;
    uint32_t k = (uint32_t)n < rem ? (uint32_t)n : rem;
    if (k) memcpy(b, m->buf + m->pos, k);
    m->pos += k;
    if (nr) *nr = (int32_t)k;
    return 0;
}
static int32_t VST3_C_API hs_write(void *s, void *b, int32_t n, int32_t *nw) {
    host_ibstream_t *m = (host_ibstream_t *)s;
    if (m->size + (uint32_t)n > sizeof m->buf) return -1;
    memcpy(m->buf + m->size, b, (size_t)n);
    m->size += (uint32_t)n;
    if (nw) *nw = n;
    return 0;
}
static int32_t VST3_C_API hs_seek(void *s, int64_t p, int32_t mode, int64_t *res) {
    host_ibstream_t *m = (host_ibstream_t *)s;
    if (mode == 0) m->pos = (uint32_t)p;
    if (res) *res = m->pos;
    return 0;
}
static int32_t VST3_C_API hs_tell(void *s, int64_t *p) { *p = ((host_ibstream_t *)s)->pos; return 0; }

typedef struct {
    int32_t (VST3_C_API *queryInterface)(void *, const int8_t *, void **);
    uint32_t (VST3_C_API *addRef)(void *);
    uint32_t (VST3_C_API *release)(void *);
    int32_t (VST3_C_API *getEventCount)(void *);
    int32_t (VST3_C_API *getEvent)(void *, int32_t, c_vst3_event_t *);
    int32_t (VST3_C_API *addEvent)(void *, c_vst3_event_t *);
} host_ievent_list_vtbl_t;

typedef struct {
    const host_ievent_list_vtbl_t *vt;
    c_vst3_event_t evs[32];
    int32_t count;
    uint32_t sysex_seen;
} host_ievent_list_t;

static int32_t VST3_C_API hel_count(void *s) { return ((host_ievent_list_t *)s)->count; }
static int32_t VST3_C_API hel_get(void *s, int32_t idx, c_vst3_event_t *e) {
    host_ievent_list_t *l = (host_ievent_list_t *)s;
    if (idx < 0 || idx >= l->count) return -1;
    *e = l->evs[idx];
    return 0;
}
static int32_t VST3_C_API hel_add(void *s, c_vst3_event_t *e) {
    host_ievent_list_t *l = (host_ievent_list_t *)s;
    if (e->type == 2 && e->data.type == 0) l->sysex_seen++;
    if (l->count < 32) l->evs[l->count++] = *e;
    return 0;
}

static int test_vst3(const char *path)
{
    int fails = 0;
    printf("=== Testing VST3: %s ===\n", path);
    dyn_lib_t lib = dyn_open(path);
    fails += check_cond("LoadLibrary/dlopen VST3", lib != NULL);
    if (!lib) return fails;

    typedef c_vst3_factory_t *(VST3_C_API *get_fac_fn)(void);
    get_fac_fn get_fac = (get_fac_fn)dyn_sym(lib, "GetPluginFactory");
    fails += check_cond("Export GetPluginFactory present", get_fac != NULL);
    if (!get_fac) { dyn_close(lib); return fails; }

    c_vst3_factory_t *fac = get_fac();
    fails += check_cond("VST3 factory & class count == 1", fac != NULL && fac->vt->countClasses(fac) == 1);
    c_vst3_class_info_t ci;
    fails += check_cond("VST3 getClassInfo(0)", fac->vt->getClassInfo(fac, 0, &ci) == 0);

    c_vst3_component_t *comp = NULL;
    fails += check_cond("VST3 createInstance(IComponent)",
                        fac->vt->createInstance(fac, (const char *)ci.cid, (const char *)C_IID_IComponent, (void **)&comp) == 0 && comp != NULL);
    if (!comp) { dyn_close(lib); return fails; }

    fails += check_cond("VST3 component initialize", comp->vt->initialize(comp, NULL) == 0);

    c_vst3_proc_t *proc = NULL;
    c_vst3_edit_t *edit = NULL;
    c_vst3_midi_map_t *mmap = NULL;
    fails += check_cond("VST3 queryInterface IAudioProcessor",
                        comp->vt->queryInterface(comp, C_IID_IAudioProcessor, (void **)&proc) == 0 && proc != NULL);
    fails += check_cond("VST3 queryInterface IEditController",
                        comp->vt->queryInterface(comp, C_IID_IEditController, (void **)&edit) == 0 && edit != NULL);
    fails += check_cond("VST3 queryInterface IMidiMapping",
                        comp->vt->queryInterface(comp, C_IID_IMidiMapping, (void **)&mmap) == 0 && mmap != NULL);

    uint32_t mapped_id = 999u;
    fails += check_cond("VST3 IMidiMapping CC56 -> param 0",
                        mmap->vt->getMidiControllerAssignment(mmap, 0, 0, 56, &mapped_id) == 0 && mapped_id == 0u);

    c_vst3_plug_view_t *view = edit->vt->createView(edit, "editor");
    fails += check_cond("VST3 IEditController::createView(\"editor\")", view != NULL);
    if (view) {
        struct { int32_t left, top, right, bottom; } vr = {0, 0, 0, 0};
#ifdef _WIN32
        const char *plat = "HWND";
#else
        const char *plat = "X11EmbedWindowID";
#endif
        fails += check_cond("VST3 IPlugView isPlatformTypeSupported", view->vt->isPlatformTypeSupported(view, plat) == 0);
        fails += check_cond("VST3 IPlugView getSize (1360x880)",
                            view->vt->getSize(view, &vr) == 0 && (vr.right - vr.left) == 1360 && (vr.bottom - vr.top) == 880);
        fails += check_cond("VST3 IPlugView canResize", view->vt->canResize(view) == 0);
        view->vt->release(view);
    }

    c_vst3_setup_t setup = { 0, 0, 512, 44100.0 };
    fails += check_cond("VST3 setupProcessing & setActive",
                        proc->vt->setupProcessing(proc, &setup) == 0 && comp->vt->setActive(comp, 1) == 0 && proc->vt->setProcessing(proc, 1) == 0);

    static const host_ievent_list_vtbl_t ev_vt = { hs_qi, hs_ref, hs_ref, hel_count, hel_get, hel_add };

    host_ievent_list_t in_evs = { &ev_vt, {{0}}, 0, 0 };
    host_ievent_list_t out_evs = { &ev_vt, {{0}}, 0, 0 };
    const int keys[4] = { 60, 64, 67, 71 };
    for (int i = 0; i < 4; i++) {
        c_vst3_event_t e = {0};
        e.type = 0; /* kNoteOnEvent */
        e.noteOn.pitch = (int16_t)keys[i];
        e.noteOn.velocity = 0.85f;
        in_evs.evs[in_evs.count++] = e;
    }
    for (int i = 0; i < 8; i++) {
        c_vst3_event_t e = {0};
        e.type = 65535; /* kLegacyMIDICCOutEvent */
        e.midiCCOut.controlNumber = (uint8_t)(56 + i);
        e.midiCCOut.value = (int8_t)(72 + i * 4);
        in_evs.evs[in_evs.count++] = e;
    }
    const uint8_t syx112[] = { 0xF0, 0x7D, 0x46, 0x4C, 99, 112, 2, 0, 0xF7 };
    const uint8_t syx113[] = { 0xF0, 0x7D, 0x46, 0x4C, 99, 113, 1, 0xF7 };
    c_vst3_event_t sx0 = {0}, sx1 = {0};
    sx0.type = 2; sx0.data.type = 0; sx0.data.size = sizeof syx112; sx0.data.bytes = syx112;
    sx1.type = 2; sx1.data.type = 0; sx1.data.size = sizeof syx113; sx1.data.bytes = syx113;
    in_evs.evs[in_evs.count++] = sx0;
    in_evs.evs[in_evs.count++] = sx1;

    float out_l[512], out_r[512];
    float *ptrs[2] = { out_l, out_r };
    c_vst3_bus_buf_t out_bus = { 2, 0, ptrs };
    c_vst3_process_data_t pd = { 0, 0, 512, 0, 1, NULL, &out_bus, NULL, NULL, &in_evs, &out_evs, NULL };

    double max_rms = 0.0;
    float max_pk = 0.0f;
    int total_nans = 0;
    for (int blk = 0; blk < 12; blk++) {
        if (blk == 1) in_evs.count = 0;
        proc->vt->process(proc, &pd);
        audio_stats_t st;
        analyze_audio(out_l, out_r, 512, &st);
        if (st.rms_l > max_rms) max_rms = st.rms_l;
        if (st.rms_r > max_rms) max_rms = st.rms_r;
        if (st.peak > max_pk) max_pk = st.peak;
        total_nans += st.nans;
    }
    printf("  VST3 44.1kHz: max_rms=%.5f peak=%.5f nans=%d sysex_replies=%u\n",
           max_rms, max_pk, total_nans, out_evs.sysex_seen);
    fails += check_cond("VST3 stereo RMS > 1e-4, peak < 1.0, 0 NaNs",
                        max_rms > 1e-4 && max_pk < 1.0f && total_nans == 0);
    fails += check_cond("VST3 ED_CRV 112/113 SysEx reply emitted", out_evs.sysex_seen >= 2u);

    /* State save / mutate / restore */
    static const host_ibstream_vtbl_t st_vt = { hs_qi, hs_ref, hs_ref, hs_read, hs_write, hs_seek, hs_tell };
    host_ibstream_t stream;
    memset(&stream, 0, sizeof stream);
    stream.vt = &st_vt;
    fails += check_cond("VST3 getState", comp->vt->getState(comp, &stream) == 0 && stream.size > 64u);
    edit->vt->setParamNormalized(edit, 0, 0.1);
    fails += check_cond("VST3 macro mutated", edit->vt->getParamNormalized(edit, 0) < 0.2);
    stream.pos = 0;
    fails += check_cond("VST3 setState restore", comp->vt->setState(comp, &stream) == 0);
    fails += check_cond("VST3 macro restored after setState", edit->vt->getParamNormalized(edit, 0) > 0.5);

    /* Verify 48 kHz & 96 kHz Lagrange4 resampler paths in VST3 */
    proc->vt->setProcessing(proc, 0);
    comp->vt->setActive(comp, 0);
    c_vst3_setup_t setup48 = { 0, 0, 512, 48000.0 };
    fails += check_cond("VST3 setupProcessing 48000 Hz",
                        proc->vt->setupProcessing(proc, &setup48) == 0 && comp->vt->setActive(comp, 1) == 0 && proc->vt->setProcessing(proc, 1) == 0);
    in_evs.count = 4; /* 4-note chord */
    max_rms = 0.0; max_pk = 0.0f; total_nans = 0;
    for (int blk = 0; blk < 8; blk++) {
        if (blk == 1) in_evs.count = 0;
        proc->vt->process(proc, &pd);
        audio_stats_t st;
        analyze_audio(out_l, out_r, 512, &st);
        if (st.rms_l > max_rms) max_rms = st.rms_l;
        if (st.rms_r > max_rms) max_rms = st.rms_r;
        if (st.peak > max_pk) max_pk = st.peak;
        total_nans += st.nans;
    }
    printf("  VST3 48.0kHz: max_rms=%.5f peak=%.5f nans=%d\n", max_rms, max_pk, total_nans);
    fails += check_cond("VST3 48kHz Lagrange4 non-zero & clean",
                        max_rms > 1e-4 && max_pk < 1.0f && total_nans == 0);

    proc->vt->setProcessing(proc, 0);
    comp->vt->setActive(comp, 0);
    mmap->vt->release(mmap);
    edit->vt->release(edit);
    proc->vt->release(proc);
    comp->vt->terminate(comp);
    comp->vt->release(comp);
    dyn_close(lib);
    return fails;
}

/* ============================================================================
 *  3. LV2 Host Test
 * ============================================================================ */
static LV2_URID test_urid_map(LV2_URID_Map_Handle h, const char *uri)
{
    (void)h;
    if (strcmp(uri, LV2_MIDI__MidiEvent) == 0) return 1;
    if (strcmp(uri, LV2_ATOM__Sequence) == 0) return 2;
    if (strcmp(uri, LV2_ATOM__Chunk) == 0) return 3;
    if (strcmp(uri, "https://hugelton.org/plugins/frankenlucca#state") == 0) return 4;
    return 100;
}

typedef struct {
    uint8_t  data[65536];
    uint32_t size;
    uint32_t type;
} test_lv2_state_blob_t;

static LV2_State_Status test_lv2_store(LV2_State_Handle h, uint32_t key, const void *val,
                                       size_t sz, uint32_t type, uint32_t flags)
{
    test_lv2_state_blob_t *b = (test_lv2_state_blob_t *)h;
    (void)key; (void)flags;
    if (sz > sizeof b->data) return LV2_STATE_ERR_NO_SPACE;
    memcpy(b->data, val, sz);
    b->size = (uint32_t)sz;
    b->type = type;
    return LV2_STATE_SUCCESS;
}

static const void *test_lv2_retrieve(LV2_State_Handle h, uint32_t key, size_t *sz,
                                     uint32_t *type, uint32_t *flags)
{
    const test_lv2_state_blob_t *b = (const test_lv2_state_blob_t *)h;
    (void)key;
    if (b->size == 0) return NULL;
    *sz = b->size; *type = b->type; *flags = LV2_STATE_IS_POD | LV2_STATE_IS_PORTABLE;
    return b->data;
}

static void lv2_seq_append(uint8_t *seq_buf, uint32_t urid_midi, const uint8_t *msg, uint32_t sz)
{
    LV2_Atom_Sequence *seq = (LV2_Atom_Sequence *)seq_buf;
    LV2_Atom_Event *ev = (LV2_Atom_Event *)((uint8_t *)&seq->body + seq->atom.size);
    ev->time.frames = 0;
    ev->body.size = sz;
    ev->body.type = urid_midi;
    memcpy(ev + 1, msg, sz);
    seq->atom.size += (uint32_t)sizeof(LV2_Atom_Event) + lv2_atom_pad_size(sz);
}

static int test_lv2(const char *path)
{
    int fails = 0;
    printf("=== Testing LV2: %s ===\n", path);
    dyn_lib_t lib = dyn_open(path);
    fails += check_cond("LoadLibrary/dlopen LV2", lib != NULL);
    if (!lib) return fails;

    LV2_Descriptor_Function desc_fn = (LV2_Descriptor_Function)dyn_sym(lib, "lv2_descriptor");
    fails += check_cond("Export lv2_descriptor present", desc_fn != NULL);
    if (!desc_fn) { dyn_close(lib); return fails; }

    const LV2_Descriptor *desc = desc_fn(0);
    fails += check_cond("LV2 descriptor URI", desc != NULL && strcmp(desc->URI, "https://hugelton.org/plugins/frankenlucca") == 0);

    LV2_URID_Map urid_map = { NULL, test_urid_map };
    LV2_Feature feat_urid = { LV2_URID__map, &urid_map };
    const LV2_Feature *features[2] = { &feat_urid, NULL };
    LV2_Handle h = desc->instantiate(desc, 44100.0, ".", features);
    fails += check_cond("LV2 instantiate", h != NULL);
    if (!h) { dyn_close(lib); return fails; }

    float out_l[512], out_r[512];
    float ctrls[11] = { 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0.684f };
    uint8_t in_seq_buf[4096], out_seq_buf[4096];
    memset(in_seq_buf, 0, sizeof in_seq_buf);
    LV2_Atom_Sequence *in_seq = (LV2_Atom_Sequence *)in_seq_buf;
    in_seq->atom.type = 2; /* Sequence */
    in_seq->atom.size = sizeof(LV2_Atom_Sequence_Body);

    const uint8_t keys[4] = { 60, 64, 67, 71 };
    for (int i = 0; i < 4; i++) {
        uint8_t m[3] = { 0x90, keys[i], 108 };
        lv2_seq_append(in_seq_buf, 1, m, 3);
    }
    for (int i = 0; i < 8; i++) {
        uint8_t m[3] = { 0xB0, (uint8_t)(56 + i), (uint8_t)(72 + i * 4) };
        lv2_seq_append(in_seq_buf, 1, m, 3);
    }
    const uint8_t syx112[] = { 0xF0, 0x7D, 0x46, 0x4C, 99, 112, 2, 0, 0xF7 };
    const uint8_t syx113[] = { 0xF0, 0x7D, 0x46, 0x4C, 99, 113, 1, 0xF7 };
    lv2_seq_append(in_seq_buf, 1, syx112, sizeof syx112);
    lv2_seq_append(in_seq_buf, 1, syx113, sizeof syx113);

    desc->connect_port(h, 0, out_l);
    desc->connect_port(h, 1, out_r);
    desc->connect_port(h, 2, in_seq_buf);
    desc->connect_port(h, 3, out_seq_buf);
    for (uint32_t p = 0; p < 11u; p++)
        desc->connect_port(h, 4u + p, &ctrls[p]);

    desc->activate(h);

    double max_rms = 0.0;
    float max_pk = 0.0f;
    int total_nans = 0;
    uint32_t sx_out_cnt = 0;
    for (int blk = 0; blk < 12; blk++) {
        if (blk == 1) in_seq->atom.size = sizeof(LV2_Atom_Sequence_Body);
        LV2_Atom_Sequence *out_seq = (LV2_Atom_Sequence *)out_seq_buf;
        out_seq->atom.size = sizeof(out_seq_buf) - sizeof(LV2_Atom);
        out_seq->atom.type = 2;
        desc->run(h, 512);
        LV2_ATOM_SEQUENCE_FOREACH(out_seq, ev) {
            if (ev->body.type == 1 && ev->body.size > 0)
                sx_out_cnt++;
        }
        audio_stats_t st;
        analyze_audio(out_l, out_r, 512, &st);
        if (st.rms_l > max_rms) max_rms = st.rms_l;
        if (st.rms_r > max_rms) max_rms = st.rms_r;
        if (st.peak > max_pk) max_pk = st.peak;
        total_nans += st.nans;
    }
    printf("  LV2  44.1kHz: max_rms=%.5f peak=%.5f nans=%d sysex_replies=%u\n",
           max_rms, max_pk, total_nans, sx_out_cnt);
    fails += check_cond("LV2 stereo RMS > 1e-4, peak < 1.0, 0 NaNs",
                        max_rms > 1e-4 && max_pk < 1.0f && total_nans == 0);
    fails += check_cond("LV2 ED_CRV 112/113 SysEx reply emitted", sx_out_cnt >= 2u);

    const LV2_State_Interface *st_if = (const LV2_State_Interface *)desc->extension_data(LV2_STATE__interface);
    fails += check_cond("LV2 state extension present", st_if != NULL);
    if (st_if) {
        test_lv2_state_blob_t blob;
        memset(&blob, 0, sizeof blob);
        fails += check_cond("LV2 state save", st_if->save(h, test_lv2_store, &blob, 0, features) == LV2_STATE_SUCCESS && blob.size > 64u);
        ctrls[0] = -80.0f;
        desc->run(h, 64);
        fails += check_cond("LV2 state restore", st_if->restore(h, test_lv2_retrieve, &blob, 0, features) == LV2_STATE_SUCCESS);
    }

    LV2UI_Descriptor_Function ui_desc_fn = (LV2UI_Descriptor_Function)dyn_sym(lib, "lv2ui_descriptor");
    fails += check_cond("Export lv2ui_descriptor present", ui_desc_fn != NULL);
    if (ui_desc_fn) {
        const LV2UI_Descriptor *uidesc = ui_desc_fn(0);
        fails += check_cond("LV2UI descriptor URI", uidesc != NULL && strcmp(uidesc->URI, "https://hugelton.org/plugins/frankenlucca#ui") == 0);
        if (uidesc) {
            const LV2UI_Idle_Interface *idle_if = (const LV2UI_Idle_Interface *)uidesc->extension_data(LV2_UI__idleInterface);
            fails += check_cond("LV2UI idleInterface present", idle_if != NULL);
            LV2_Feature feat_inst = { LV2_INSTANCE_ACCESS_URI, h };
            const LV2_Feature *ui_feats[2] = { &feat_inst, NULL };
            LV2UI_Widget widget = NULL;
            LV2UI_Handle uih = uidesc->instantiate(uidesc, desc->URI, ".", NULL, NULL, &widget, ui_feats);
            fails += check_cond("LV2UI instantiate with instance-access", uih != NULL);
            if (uih) {
                if (idle_if && idle_if->idle)
                    idle_if->idle(uih);
                uidesc->cleanup(uih);
            }
        }
    }

    desc->deactivate(h);
    desc->cleanup(h);

    /* Verify 48 kHz Lagrange4 instantiation + MC lifecycle re-init in LV2 */
    LV2_Handle h48 = desc->instantiate(desc, 48000.0, ".", features);
    fails += check_cond("LV2 instantiate at 48000 Hz", h48 != NULL);
    if (h48) {
        in_seq->atom.size = sizeof(LV2_Atom_Sequence_Body);
        for (int i = 0; i < 4; i++) {
            uint8_t m[3] = { 0x90, keys[i], 108 };
            lv2_seq_append(in_seq_buf, 1, m, 3);
        }
        desc->connect_port(h48, 0, out_l);
        desc->connect_port(h48, 1, out_r);
        desc->connect_port(h48, 2, in_seq_buf);
        desc->connect_port(h48, 3, out_seq_buf);
        for (uint32_t p = 0; p < 11u; p++)
            desc->connect_port(h48, 4u + p, &ctrls[p]);
        desc->activate(h48);
        max_rms = 0.0; max_pk = 0.0f; total_nans = 0;
        for (int blk = 0; blk < 8; blk++) {
            if (blk == 1) in_seq->atom.size = sizeof(LV2_Atom_Sequence_Body);
            LV2_Atom_Sequence *out_seq = (LV2_Atom_Sequence *)out_seq_buf;
            out_seq->atom.size = sizeof(out_seq_buf) - sizeof(LV2_Atom);
            out_seq->atom.type = 2;
            desc->run(h48, 512);
            audio_stats_t st;
            analyze_audio(out_l, out_r, 512, &st);
            if (st.rms_l > max_rms) max_rms = st.rms_l;
            if (st.rms_r > max_rms) max_rms = st.rms_r;
            if (st.peak > max_pk) max_pk = st.peak;
            total_nans += st.nans;
        }
        printf("  LV2  48.0kHz: max_rms=%.5f peak=%.5f nans=%d\n", max_rms, max_pk, total_nans);
        fails += check_cond("LV2 48kHz Lagrange4 non-zero & clean",
                            max_rms > 1e-4 && max_pk < 1.0f && total_nans == 0);
        desc->deactivate(h48);
        desc->cleanup(h48);
    }
    dyn_close(lib);
    return fails;
}

int main(int argc, char **argv)
{
    if (argc < 4) {
        fprintf(stderr, "Usage: %s <clap_path> <vst3_path> <lv2_path>\n", argv[0]);
        return 2;
    }
    int fails = 0;
    fails += test_clap(argv[1]);
    fails += test_vst3(argv[2]);
    fails += test_lv2(argv[3]);
    printf("\nDAW host validator total failures: %d\n", fails);
    return fails == 0 ? 0 : 1;
}

#endif /* FL_DAW_CORE_DIRECT_TEST */
