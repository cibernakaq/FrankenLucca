/* SPDX-License-Identifier: GPL-3.0-only
 * Shared native C core for FrankenLucca Unleashed DAW plugins (CLAP / LV2 / VST3).
 * Compiles Felucca Unleashed firmware natively in C/C++ with zero Emscripten
 * dependency: 44.1 kHz DSP, 4-point Lagrange host-rate resampler, multi-core worker pool,
 * MIDI IN, 8 Macro CCs (56..63), SysEx ED_CRV 112-115 dispatch, .f11/.u1p serialization,
 * and lazy 240x180 / 480x360 RGB565 framebuffer hook. */

#include <math.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#ifdef _MSC_VER
#  ifndef _CRT_SECURE_NO_WARNINGS
#    define _CRT_SECURE_NO_WARNINGS
#  endif
#endif

#include "fl_daw_core.h"

/* Reusable multi-core worker pool (hooks MC_WORKERS / MC_SUBMIT / MC_WAIT_ALL / C1_* before core.h) */
#ifdef _WIN32
#  ifndef NOGDI
#    define NOGDI
#  endif
#  ifndef NOMINMAX
#    define NOMINMAX
#  endif
#endif
#include "../../platform/fl_mc_posix.c"
#ifdef _WIN32
#  ifdef near
#    undef near
#  endif
#  ifdef far
#    undef far
#  endif
#  ifdef NEAR
#    undef NEAR
#  endif
#  ifdef FAR
#    undef FAR
#  endif
#  ifdef IN
#    undef IN
#  endif
#  ifdef OUT
#    undef OUT
#  endif
#endif

/* Strip GCC/JieLi section/packed attributes inside firmware C sources as hostsim.c does */
#ifndef __attribute__
#  define __attribute__(x)
#  define FL_DAW_DEFINED_ATTR 1
#endif

/* Isolate firmware libc helpers (felucca_memset / felucca_memcpy / felucca_memcmp) */
#define memset felucca_memset
#define memcpy felucca_memcpy
#define memcmp felucca_memcmp
#include "felucca_tables.h"
#include "libc.c"
#undef memset
#undef memcpy
#undef memcmp

/* Build configuration matching Felucca Unleashed full desktop/Pi host */
#ifndef FELUCCA_WEB
#  define FELUCCA_WEB 1
#endif
#ifndef FELUCCA_UNLEASHED
#  define FELUCCA_UNLEASHED 1
#endif
#ifndef FELUCCA_SLICE
#  define FELUCCA_SLICE 1
#endif
#ifndef FELUCCA_ADPCM
#  define FELUCCA_ADPCM 1
#endif
#ifndef FELUCCA_FM4
#  define FELUCCA_FM4 0
#endif
#ifndef FELUCCA_CPU2
#  define FELUCCA_CPU2 1
#endif
#ifndef FELUCCA_CDC
#  define FELUCCA_CDC 1
#endif
#ifndef FELUCCA_FLASH
#  define FELUCCA_FLASH 1
#endif
#ifndef FELUCCA_OTA
#  define FELUCCA_OTA 1
#endif
#ifndef FELUCCA_UAC
#  define FELUCCA_UAC 0
#endif
#ifndef FELUCCA_UART
#  define FELUCCA_UART 0
#endif
#ifndef FM1CORE_RFM1
#  define FM1CORE_RFM1 1
#endif
#ifndef FELUCCA_ID
#  define FELUCCA_ID "FM-1_918"
#endif
#ifndef FELUCCA_VERSION
#  define FELUCCA_VERSION "v1.00"
#endif
#ifndef FL_IN
#  define FL_IN(o, n, lo, hi) ((o) >= (lo) && (o) <= (hi) && (n) <= (hi) - (o))
#endif

/* ---- Simulated FM-1 HAL & 1 MiB NOR flash ---- */
static uint8_t nor[0x100000];
#define SMP_USER_XIP(k) ((const uint8_t *)nor + SMP_USER_BASE + (k) * SMP_USER_SIZE)
static struct { volatile uint32_t notes, buttons; } fm1_in;
static void fm1_delay_ms(uint32_t ms) { (void)ms; }

#define FM1_TICKS_PER_US 24u
static uint32_t daw_ticks;
static uint32_t fm1_ticks(void) { return daw_ticks; }

/* ---- Sound & DSP core ---- */
#include "core.h"
#include "engines.c"
#include "params.c"
#include "mod.c"
#include "voice.c"
#include "slicer.c"
#include "fx.c"

/* ---- USB / MIDI / Sequencer / Audio ---- */
#include "usb.c"
#if FELUCCA_UART
#  include "midi_uart.c"
#endif
#include "song_chain.c"
#include "seq.c"

static uint32_t daw_half;
#define FM1_AUDIO_HALF 1u
static uint8_t fm1_audio_pending(void) { return FM1_AUDIO_HALF; }
static void fm1_audio_ack_aux(uint8_t p) { (void)p; }
static uint32_t fm1_audio_free_half(void) { return daw_half; }
static void fm1_audio_ack_half(void) {}
static void fm1_audio_init(int32_t *buf, uint32_t words, void (*isr)(void), uint32_t prio)
{ (void)buf; (void)words; (void)isr; (void)prio; }
static void fm1_audio_stop(void) {}
void isr_alnk0(void) {}
#include "audio.c"
#if FELUCCA_UNLEASHED
#include "unleashed/mi/mi_fx.h"
#include "unleashed/mi/mi_synth.h"
#endif

/* ---- Panel, LEDs, & 480x360 Screen ---- */
#define FM1_NCOL 11u
static const int8_t FM1_KEYMAP[6][FM1_NCOL] = {
    {-1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1},
    { 5, 11,  4, 10,  3,  9,  2,  8, -1, -1, -1},
    {34, 35, 36, 37, 38, 40, 39, 13,  7,  6, 12},
    {23, 24, 25, 26, 27, 28, 29, 30, 31, 32, 33},
    { 0,  1, 15, 14, 17, 16, 19, 18, 20, 21, 22},
    {-1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1},
};
static uint8_t fm1_led[FM1_NCOL], fm1_led_dim[FM1_NCOL], fm1_led_breath[FM1_NCOL], fm1_led_mid[FM1_NCOL];
static uint32_t daw_dim_lo;
static void fm1_led_dim_level(uint32_t lo) { daw_dim_lo = lo; }
#include "fm1_led_anim.h"
static uint32_t daw_anim_t0, daw_anim_glow, daw_anim_run, daw_anim_idle;
static uint32_t daw_anim_frame(void) { return (daw_ticks - daw_anim_t0) / (1100u * FM1_TICKS_PER_US); }
static void fm1_led_anim_start(uint32_t glow)
{
    daw_anim_idle = 0;
    memset(fm1_led, 0, sizeof fm1_led);
    memset(fm1_led_dim, 0, sizeof fm1_led_dim);
    memset(fm1_led_breath, 0, sizeof fm1_led_breath);
    memset(fm1_led_mid, 0, sizeof fm1_led_mid);
    daw_anim_t0 = daw_ticks;
    daw_anim_glow = glow != 0u;
    daw_anim_run = 1;
}
static int fm1_led_anim_on(void)
{
    if (daw_anim_run && daw_anim_idle && (fm1_in.notes || fm1_in.buttons))
        daw_anim_run = 0;
    if (daw_anim_run && !daw_anim_idle && (daw_anim_frame() >= FM1_ANIM_FRAMES || fm1_in.notes || fm1_in.buttons)) {
        uint32_t c, r;
        daw_anim_run = 0;
        for (c = 0; c < FM1_NCOL; c++)
            for (r = 1; r < 5u; r++)
                if (daw_anim_glow && FM1_KEYMAP[r][c] >= 0)
                    fm1_led_dim[c] |= (uint8_t)(1u << r);
    }
    return (int)daw_anim_run;
}
static void fm1_led_idle_start(uint32_t glow) { fm1_led_anim_start(glow); daw_anim_idle = 1; }
static int fm1_led_idle_on(void) { return fm1_led_anim_on() && daw_anim_idle; }
static void fm1_led_anim_stop(void) { daw_anim_run = 0; }
#ifndef DAW_CUSTOM_INPUT
static uint32_t fm1_input_edges(uint32_t *released) { if (released) *released = 0; return 0; }
static uint32_t fm1_input_note_edges(void) { return 0; }
static int32_t fm1_enc_take(uint32_t e) { (void)e; return 0; }
#endif
static void fm1_input_init(void) {}
static void fm1_input_tick(void) {}
static void fm1_wdt_feed(void) { fm1_ms++; }
static void fm1_irq_off(void) {}
static void fm1_irq_on(void) {}

static uint32_t daw_fb_w = 480u, daw_fb_h = 360u;
static uint16_t daw_fb[480u * 360u];
static uint32_t daw_draws;
static void lcd_fill(uint32_t x, uint32_t y, uint32_t w, uint32_t h, uint16_t c)
{
    uint32_t i, j;
    uint16_t sw = (uint16_t)((c >> 8) | (c << 8));
    for (j = 0; j < h && y + j < daw_fb_h; j++)
        for (i = 0; i < w && x + i < daw_fb_w; i++)
            daw_fb[(y + j) * daw_fb_w + x + i] = sw;
    daw_draws++;
}
static void lcd_blit(uint32_t x, uint32_t y, uint32_t w, uint32_t h, const uint16_t *p)
{
    uint32_t i, j;
    for (j = 0; j < h && y + j < daw_fb_h; j++)
        for (i = 0; i < w && x + i < daw_fb_w; i++)
            daw_fb[(y + j) * daw_fb_w + x + i] = p[j * w + i];
    daw_draws++;
}
static void lcd_sync(void) {}
static void lcd_power(uint32_t s)
{
    if (!s) {
        memset(daw_fb, 0, sizeof daw_fb);
        daw_draws++;
    }
}
static void lcd_wake_now(void) {}
static void lcd_init(void) {}

#include "gfx.c"
#include "panel.c"
#include "ui.c"
#include "menu_items.c"
#include "icons.c"
#include "ui_graph.c"
#include "ui_draw.c"
#include "ui_menu.c"
#include "ui_input.c"
#include "ui_layer.c"

/* ---- Flash storage & Projects & Unleashed FS1/P600 ---- */
static uint8_t flash_ok = 1;
static int st_read(uint32_t off, void *dst, uint32_t n)
{
    if (off >= sizeof nor || n > sizeof nor - off)
        return -1;
    memcpy(dst, nor + off, n);
    return 0;
}
static int st_erase(uint32_t off)
{
    if (off >= sizeof nor || 4096u > sizeof nor - off)
        return -8;
    memset(nor + (off & ~4095u), 0xFF, 4096);
    return 0;
}
static int st_prog(uint32_t off, const void *src, uint32_t n)
{
    const uint8_t *s = (const uint8_t *)src;
    uint32_t i;
    if (off >= sizeof nor || n > sizeof nor - off)
        return -8;
    for (i = 0; i < n; i++)
        nor[off + i] &= s[i];
    return 0;
}
static int fl_erase4k(uint32_t off, uint32_t *took)
{
    if (took) *took = 0;
    return st_erase(off);
}
static int fl_write(uint32_t off, const void *p, uint32_t n) { return st_prog(off, p, n); }
static void fl_inval(uint32_t off, uint32_t n) { (void)off; (void)n; }
static void audio_silence(void) {}
static uint32_t irq_save(void) { return 0; }
static void irq_restore(uint32_t f) { (void)f; }
static uint32_t fl_jedec_ram(void) { return 0x856014u; }
static void fl_plain_window_init(void) {}
#define FL_FAR(fn) (fn)

#include "storage.c"
#include "upreset.c"
#include "project.c"
#include "unleashed/fs1_ul.c"
#include "unleashed/p600/p600_store.c"

/* ---- OTA & Editor (handles ED_CRV 112-115 and all FL SysEx) ---- */
static void fm1_enter_update(const uint8_t *parm) { (void)parm; }
#include "ota.c"
#include "ota_hw.c"
#include "editor.c"

/* ---- Main loop & Master ADC HAL ---- */
typedef struct { uint32_t magic, count, vec, pc, emu, dbg, rets, core; } fm1_crash_t;
#define FM1_CRASH_MAGIC 0x43525348u
static fm1_crash_t fm1_crash;
static struct { uint8_t p3_rst, wdt_con; uint32_t rst_src; } fm1_boot;
uint32_t _data_start[1], _data_end[1], _data_load[1], _bss_start[1], _bss_end[1];
uint32_t _pool_start[1], _pool_end[1], _rt_start[1], _rt_end[1], _rt_load[1];
static uint32_t daw_master_adc = 700;
enum { FM1_ADC_BATT = 3, FM1_ADC_MASTER = 4 };
static int32_t fm1_adc_read(uint32_t ch) { return ch == FM1_ADC_MASTER ? (int32_t)daw_master_adc : 620; }
static void fm1_adc_init(void) {}
static void fm1_timer5_ack(void) {}
static void fm1_timer5_start(void (*isr)(void), uint32_t prio) { (void)isr; (void)prio; }
void isr_timer5(void) {}
static void fm1_reboot(void) {}
static void fm1_enter_uboot(void) {}
static void fm1_guard_lock_top(void) {}
static void fm1_irq_enable_all(void) {}
static void fm1_irq_init(void) {}
static void fm1_time_init(void) {}
static void fm1_reset_reason(void) {}
static void fm1_wdt_arm(uint32_t v) { (void)v; }
static void fm1_mailbox_clear(void) {}
static void fm1_guard_enable(uint32_t m) { (void)m; }
enum { FM1_GUARD_STACK = 1, FM1_GUARD_WRITE = 2, FM1_GUARD_BUS = 4, FM1_GUARD_PC = 8 };
static uint8_t fm1_cpu1_on, fm1_cpu1_gave_up;
static void fm1_cpu1_stop(void) {}
static int fm1_cpu1_start(void) { return -1; }
static void cdc_task(void) {}
#define usb_poll() ((void)0)
#define usb_start() ((void)0)
#define usb_retry(ms) ((void)(ms))
#define usb_detach() ((void)0)
#include "master.c"
#include "main.c"
#undef usb_poll
#undef usb_start
#undef usb_retry
#undef usb_detach

#ifdef FL_DAW_DEFINED_ATTR
#  undef __attribute__
#  undef FL_DAW_DEFINED_ATTR
#endif

/* ============================================================================
 *  DAW Core Context, 44.1 kHz Audio Ring, Resampler, SysEx Queue & State API
 * ============================================================================ */

#define DAW_RING_FRAMES 4096u
#define DAW_SYSEX_SLOTS 16u
#define DAW_SYSEX_MAX   8192u

struct fl_daw_ctx {
    double   host_sr;
    uint32_t active;
    /* 44.1 kHz ring buffer */
    float    ring_l[DAW_RING_FRAMES];
    float    ring_r[DAW_RING_FRAMES];
    uint32_t ring_w;
    uint32_t ring_r_idx;
    uint32_t samples_due;
    uint32_t last_ui_ms;
    /* 4-point Lagrange resampler state (bypassed when host_sr == 44100 Hz) */
    double   resamp_phase;
    double   ain_resamp_phase;
    float    hist_l[4];
    float    hist_r[4];
    int      resamp_primed;
    uint8_t  fb_requested;
    uint8_t  fb_dirty;
    /* Outgoing SysEx message queue */
    uint8_t  sx_msgs[DAW_SYSEX_SLOTS][DAW_SYSEX_MAX];
    uint32_t sx_lens[DAW_SYSEX_SLOTS];
    uint32_t sx_w;
    uint32_t sx_r;
    uint8_t  sx_cur[DAW_SYSEX_MAX];
    uint32_t sx_cur_len;
    int      sx_collecting;
};

static struct fl_daw_ctx g_daw_singleton;
static int g_daw_in_use = 0;
static int g_daw_mc_refs = 0;

static void daw_drain_sysex_tx(fl_daw_t *ctx)
{
    while (so_r != so_w) {
        uint32_t p = sx_out_q[so_r++ % SXQ];
        uint32_t cin = p & 15u;
        uint32_t n = (cin == 4u || cin == 7u) ? 3u : (cin == 6u ? 2u : 1u);
        uint32_t i;
        for (i = 0; i < n; i++) {
            uint8_t b = (uint8_t)(p >> (8u * (i + 1u)));
            if (b == 0xF0u) {
                ctx->sx_collecting = 1;
                ctx->sx_cur_len = 0;
                ctx->sx_cur[ctx->sx_cur_len++] = b;
            } else if (ctx->sx_collecting) {
                if (ctx->sx_cur_len < DAW_SYSEX_MAX)
                    ctx->sx_cur[ctx->sx_cur_len++] = b;
                if (b == 0xF7u) {
                    ctx->sx_collecting = 0;
                    if (ctx->sx_w - ctx->sx_r < DAW_SYSEX_SLOTS) {
                        uint32_t slot = ctx->sx_w++ % DAW_SYSEX_SLOTS;
                        memcpy(ctx->sx_msgs[slot], ctx->sx_cur, ctx->sx_cur_len);
                        ctx->sx_lens[slot] = ctx->sx_cur_len;
                    }
                    ctx->sx_cur_len = 0;
                }
            }
        }
    }
}

static void daw_step_ms(fl_daw_t *ctx)
{
    fm1_ms++;
    daw_ticks += 1000u * FM1_TICKS_PER_US;
    ctx->samples_due += FS;
    while (ctx->samples_due >= 1000u * HALF_FRAMES) {
        uint32_t k;
        const int32_t *o = &abuf[daw_half * HALF_WORDS];
        ctx->samples_due -= 1000u * HALF_FRAMES;
        fm1_alnk0_irq();
        if (ul_f32_out_valid && abuf_f32_valid[daw_half]) {
            const float *fl_p = abuf_f32_l[daw_half];
            const float *fr_p = abuf_f32_r[daw_half];
            for (k = 0; k < HALF_FRAMES; k++) {
                uint32_t idx = ctx->ring_w++ % DAW_RING_FRAMES;
                float fl = fl_p[k];
                float fr = fr_p[k];
                if (!isfinite(fl)) fl = 0.0f;
                if (!isfinite(fr)) fr = 0.0f;
                if (fl > 0.9999f) fl = 0.9999f;
                if (fl < -0.9999f) fl = -0.9999f;
                if (fr > 0.9999f) fr = 0.9999f;
                if (fr < -0.9999f) fr = -0.9999f;
                ctx->ring_l[idx] = fl;
                ctx->ring_r[idx] = fr;
            }
        } else {
            for (k = 0; k < HALF_FRAMES; k++) {
                uint32_t idx = ctx->ring_w++ % DAW_RING_FRAMES;
                float fl = (float)o[2u * k] / 8388608.0f;
                float fr = (float)o[2u * k + 1u] / 8388608.0f;
                if (!isfinite(fl)) fl = 0.0f;
                if (!isfinite(fr)) fr = 0.0f;
                if (fl > 0.9999f) fl = 0.9999f;
                if (fl < -0.9999f) fl = -0.9999f;
                if (fr > 0.9999f) fr = 0.9999f;
                if (fr < -0.9999f) fr = -0.9999f;
                ctx->ring_l[idx] = fl;
                ctx->ring_r[idx] = fr;
            }
        }
        daw_half ^= 1u;
    }
    if (fm1_ms - ctx->last_ui_ms >= 15u) {
        ctx->last_ui_ms = fm1_ms;
        fs1_poll_tick();
        master_poll();
        settings_poll();
        ctx->fb_dirty = 1u;
    }
    ed_service();
    daw_drain_sysex_tx(ctx);
}

static void daw_pop_44k(fl_daw_t *ctx, float *l, float *r)
{
    while (ctx->ring_w - ctx->ring_r_idx < 1u)
        daw_step_ms(ctx);
    uint32_t idx = ctx->ring_r_idx++ % DAW_RING_FRAMES;
    *l = ctx->ring_l[idx];
    *r = ctx->ring_r[idx];
}

static void daw_boot_firmware(fl_daw_t *ctx)
{
    memset(nor, 0xFF, sizeof nor);
    memset(&fm1_in, 0, sizeof fm1_in);
    memset(&song, 0, sizeof song);
    memset(trk, 0, sizeof trk);
    memset(&chain, 0, sizeof chain);
    chain_defaults(&chain_config);
    memset(&ed_w, 0, sizeof ed_w);
    memset(&ui, 0, sizeof ui);
    memset(&lys, 0, sizeof lys);
    memset(&favorites, 0, sizeof favorites);
    memset(&settings, 0, sizeof settings);
    memset(&ul_ext, 0, sizeof ul_ext);
    memset(ul_mac_v, 0, sizeof ul_mac_v);
    memset(daw_fb, 0, sizeof daw_fb);
    daw_ticks = 0;
    daw_half = 0;
    daw_draws = 0;
    daw_master_adc = 700;
    fm1_ms = 0;
    transport_req = 0;
    panic_req = 0;
    sx_ready = sx_collect = sx_busy = 0;
    so_r = so_w = mi_r = mi_w = mo_r = mo_w = 0;
    midi_in_overflow = 0;

    persist_boot();
    settings_init();
    p600_boot();
    usb_serial_apply();
    lcd_init();
    memset(&felucca_dbg, 0, sizeof felucca_dbg);
    felucca_dbg.magic = DBG_MAGIC;
    fm1_input_init();
    fm1_adc_init();
    panel_init();
    felucca_init();
    master_boot();
    kb_boot_hold = 0;
    audio_init();
#if FELUCCA_UNLEASHED
    mi_w3_bind_fx(&ul_w3_hooks);
    mi_w3_bind_synth(&ul_w3_hooks);
    mi_v220_bind_neural(&ul_v220_neural_hooks);
    ul_lufs_init(&ul_lufs_master, FS);
#endif
    usb.up = 1;
    usb.config = 1;
    ul_lay.host_w = 480u;
    ul_lay.host_h = 360u;
    ul_lay_sync();
    fs1_boot();

    /* Default DAW routing: CH1-4 omni on selected track (ROUTE_SEL = 1) or CH1-4;
     * let's set ROUTE_SEL (1) so channel 0..15 plays active track immediately in any DAW,
     * while SysEx ED_CRV 112/3 can switch tracks freely. */
    song.g[G_ROUTE] = 1;
    ui.force = 1;
    ctx->fb_dirty = 1u;

    /* Prime one audio half so the ring buffer is ready immediately */
    daw_step_ms(ctx);
}

fl_daw_t *fl_daw_create(double host_sample_rate)
{
    if (g_daw_in_use)
        return NULL;
    g_daw_in_use = 1;
    if (g_daw_mc_refs++ == 0)
        fl_mc_init();
    memset(&g_daw_singleton, 0, sizeof g_daw_singleton);
    g_daw_singleton.host_sr = (host_sample_rate > 1000.0) ? host_sample_rate : (double)FS;
    daw_boot_firmware(&g_daw_singleton);
    return &g_daw_singleton;
}

void fl_daw_destroy(fl_daw_t *ctx)
{
    if (!ctx || ctx != &g_daw_singleton || !g_daw_in_use)
        return;
    g_daw_in_use = 0;
    if (g_daw_mc_refs > 0 && --g_daw_mc_refs == 0)
        fl_mc_shutdown();
}

void fl_daw_activate(fl_daw_t *ctx, double host_sample_rate)
{
    if (!ctx)
        return;
    ctx->host_sr = (host_sample_rate > 1000.0) ? host_sample_rate : (double)FS;
    ctx->active = 1u;
    ctx->resamp_phase = 0.0;
    ctx->ain_resamp_phase = 0.0;
    ctx->resamp_primed = 0;
}

void fl_daw_deactivate(fl_daw_t *ctx)
{
    if (!ctx)
        return;
    ctx->active = 0u;
}

void fl_daw_reset(fl_daw_t *ctx)
{
    uint32_t i;
    if (!ctx)
        return;
    for (i = 0; i < NTRK; i++)
        trk_all_off(&trk[i]);
    panic_req = (1u << NTRK) - 1u;
    ctx->ring_w = ctx->ring_r_idx = 0;
    ctx->samples_due = 0;
    ctx->resamp_phase = 0.0;
    ctx->ain_resamp_phase = 0.0;
    ctx->resamp_primed = 0;
}

static inline float daw_ain_mono(const float *in_l, const float *in_r, uint32_t idx)
{
    if (in_l && in_r)
        return 0.5f * (in_l[idx] + in_r[idx]);
    return in_l ? in_l[idx] : in_r[idx];
}

static inline void daw_ain_push_f32_sample(float fv)
{
#if FELUCCA_UNLEASHED && !defined(__PI32V2__)
    ul_ain_push_f32_sample(fv);
#else
    int32_t s;
    if (!(fv >= -1.0f && fv <= 1.0f))
        fv = fv > 1.0f ? 1.0f : (fv < -1.0f ? -1.0f : 0.0f);
    s = (int32_t)lroundf(fv * 32767.0f);
    if (s > 32767) s = 32767;
    if (s < -32767) s = -32767;
    ul_ain_ring[(ul_ain_w++) & (UL_AIN_LEN - 1u)] = (int16_t)s;
#endif
}

void fl_daw_push_audio_in_f32(fl_daw_t *ctx, const float *in_l, const float *in_r, uint32_t frames)
{
    uint32_t i;
    if (!ctx || !ctx->active || (!in_l && !in_r) || frames == 0u)
        return;
    if (fabs(ctx->host_sr - (double)FS) < 0.5) {
        for (i = 0u; i < frames; i++)
            daw_ain_push_f32_sample(daw_ain_mono(in_l, in_r, i));
        return;
    }
    const double step = ctx->host_sr / (double)FS;
    while (ctx->ain_resamp_phase < (double)frames) {
        uint32_t idx0 = (uint32_t)ctx->ain_resamp_phase;
        uint32_t idx1 = (idx0 + 1u < frames) ? (idx0 + 1u) : idx0;
        float frac = (float)(ctx->ain_resamp_phase - (double)idx0);
        float s0 = daw_ain_mono(in_l, in_r, idx0);
        float s1 = daw_ain_mono(in_l, in_r, idx1);
        daw_ain_push_f32_sample(s0 + (s1 - s0) * frac);
        ctx->ain_resamp_phase += step;
    }
    ctx->ain_resamp_phase -= (double)frames;
}

static inline float daw_lagrange4(float y0, float y1, float y2, float y3, float t)
{
    const float tm1 = t - 1.0f;
    const float tm2 = t - 2.0f;
    const float tp1 = t + 1.0f;
    const float c0 = (-t * tm1 * tm2) * (1.0f / 6.0f);
    const float c1 = (tp1 * tm1 * tm2) * 0.5f;
    const float c2 = (-tp1 * t * tm2) * 0.5f;
    const float c3 = (tp1 * t * tm1) * (1.0f / 6.0f);
    return c0 * y0 + c1 * y1 + c2 * y2 + c3 * y3;
}

void fl_daw_process(fl_daw_t *ctx, float *out_l, float *out_r, uint32_t frames)
{
    uint32_t i;
    if (!ctx || !out_l || !out_r || frames == 0u)
        return;
    if (!ctx->active) {
        memset(out_l, 0, (size_t)frames * sizeof(float));
        memset(out_r, 0, (size_t)frames * sizeof(float));
        return;
    }
    /* Fast-path at native 44100 Hz */
    if (fabs(ctx->host_sr - (double)FS) < 0.5) {
        for (i = 0; i < frames; i++)
            daw_pop_44k(ctx, &out_l[i], &out_r[i]);
        return;
    }
    /* 4-point Lagrange resampler for non-44100 Hz DAW hosts */
    const double step = (double)FS / ctx->host_sr;
    if (!ctx->resamp_primed) {
        ctx->hist_l[0] = 0.0f;
        ctx->hist_r[0] = 0.0f;
        daw_pop_44k(ctx, &ctx->hist_l[1], &ctx->hist_r[1]);
        daw_pop_44k(ctx, &ctx->hist_l[2], &ctx->hist_r[2]);
        daw_pop_44k(ctx, &ctx->hist_l[3], &ctx->hist_r[3]);
        ctx->resamp_phase = 0.0;
        ctx->resamp_primed = 1;
    }
    for (i = 0; i < frames; i++) {
        while (ctx->resamp_phase >= 1.0) {
            ctx->hist_l[0] = ctx->hist_l[1];
            ctx->hist_l[1] = ctx->hist_l[2];
            ctx->hist_l[2] = ctx->hist_l[3];
            ctx->hist_r[0] = ctx->hist_r[1];
            ctx->hist_r[1] = ctx->hist_r[2];
            ctx->hist_r[2] = ctx->hist_r[3];
            daw_pop_44k(ctx, &ctx->hist_l[3], &ctx->hist_r[3]);
            ctx->resamp_phase -= 1.0;
        }
        float t = (float)ctx->resamp_phase;
        out_l[i] = daw_lagrange4(ctx->hist_l[0], ctx->hist_l[1], ctx->hist_l[2], ctx->hist_l[3], t);
        out_r[i] = daw_lagrange4(ctx->hist_r[0], ctx->hist_r[1], ctx->hist_r[2], ctx->hist_r[3], t);
        ctx->resamp_phase += step;
    }
}

void fl_daw_midi_msg(fl_daw_t *ctx, uint8_t status, uint8_t d1, uint8_t d2)
{
    uint32_t pkt;
    if (!ctx || status < 0x80u || status >= 0xF0u)
        return;
    pkt = ((uint32_t)(status >> 4)) | ((uint32_t)status << 8) |
          ((uint32_t)(d1 & 0x7Fu) << 16) | ((uint32_t)(d2 & 0x7Fu) << 24);
    (void)midi_enqueue(pkt, 1u);
}

void fl_daw_sysex_in(fl_daw_t *ctx, const uint8_t *data, uint32_t len)
{
    uint32_t i;
    if (!ctx || !data || len == 0u)
        return;
    /* Feed framed SysEx (ensure F0 .. F7 framing) */
    if (data[0] != 0xF0u)
        sysex_byte(0xF0u);
    for (i = 0; i < len; i++)
        sysex_byte(data[i]);
    if (data[len - 1u] != 0xF7u)
        sysex_byte(0xF7u);
    /* Run ed_service immediately so synchronous ED_CRV replies are ready on this block */
    ed_service();
#if FELUCCA_UNLEASHED
    if (ul_master_pot_sync >= 0) {
        daw_master_adc = (uint32_t)clamp((int32_t)ul_master_pot_sync, 0, 1023);
        master_knob = (int32_t)daw_master_adc * 16;
        song.master_q12 = master_of_pot(daw_master_adc);
        ul_master_pot_sync = -1;
        master_sync_adc = -1;
    }
#endif
    daw_drain_sysex_tx(ctx);
}

uint32_t fl_daw_pop_sysex(fl_daw_t *ctx, uint8_t *out_buf, uint32_t max_len)
{
    if (!ctx || !out_buf || ctx->sx_r == ctx->sx_w)
        return 0u;
    uint32_t slot = ctx->sx_r % DAW_SYSEX_SLOTS;
    uint32_t n = ctx->sx_lens[slot];
    if (n > max_len)
        return 0u;
    ctx->sx_r++;
    memcpy(out_buf, ctx->sx_msgs[slot], n);
    return n;
}

double fl_daw_get_param(const fl_daw_t *ctx, uint32_t id)
{
    uint32_t ti = song.sel % NTRK;
    (void)ctx;
    if (id <= FL_DAW_PARAM_MACRO7)
        return (double)ul_mac_v[ti][id];
    switch (id) {
    case FL_DAW_PARAM_TRACK:  return (double)(song.sel % NTRK);
    case FL_DAW_PARAM_ENGINE: return (double)(trk[ti].eng_req % NENGINES);
    case FL_DAW_PARAM_MASTER: return (double)daw_master_adc;
    case FL_DAW_PARAM_BPM:    return (double)clamp(song.g[G_BPM], 40, 240);
    default:                  return 0.0;
    }
}

void fl_daw_set_param(fl_daw_t *ctx, uint32_t id, double val)
{
    uint32_t ti = song.sel % NTRK;
    (void)ctx;
    if (id <= FL_DAW_PARAM_MACRO7) {
        int32_t v = (int32_t)llround(val);
        if (v < -100) v = -100;
        if (v > 100) v = 100;
        ul_mac_v[ti][id] = (int8_t)v;
        ui.force = 1;
        return;
    }
    switch (id) {
    case FL_DAW_PARAM_TRACK: {
        uint32_t tr = (uint32_t)clamp((int32_t)llround(val), 0, (int32_t)NTRK - 1);
        track_select(tr);
        ui.force = 1;
        break;
    }
    case FL_DAW_PARAM_ENGINE: {
        uint32_t eng = (uint32_t)clamp((int32_t)llround(val), 0, (int32_t)NENGINES - 1);
        if (eng_ok(eng)) {
            set_engine(eng);
            ui.force = 1;
        }
        break;
    }
    case FL_DAW_PARAM_MASTER: {
        int32_t m = (int32_t)llround(val);
        if (m < 0) m = 0;
        if (m > 1023) m = 1023;
        daw_master_adc = (uint32_t)m;
#if FELUCCA_UNLEASHED
        ul_master_pot_sync = -1;
        master_sync_adc = -1;
#endif
        master_poll();
        break;
    }
    case FL_DAW_PARAM_BPM: {
        int32_t bpm = (int32_t)llround(val);
        song.g[G_BPM] = (int16_t)clamp(bpm, 40, 240);
        ui.force = 1;
        break;
    }
    default:
        break;
    }
}

void fl_daw_param_bounds(uint32_t id, double *out_min, double *out_max, double *out_def)
{
    double lo = 0.0, hi = 1.0, def = 0.0;
    if (id <= FL_DAW_PARAM_MACRO7) {
        lo = -100.0; hi = 100.0; def = 0.0;
    } else if (id == FL_DAW_PARAM_TRACK) {
        lo = 0.0; hi = (double)(NTRK - 1u); def = 0.0;
    } else if (id == FL_DAW_PARAM_ENGINE) {
        lo = 0.0; hi = (double)(NENGINES - 1u); def = 0.0;
    } else if (id == FL_DAW_PARAM_MASTER) {
        lo = 0.0; hi = 1023.0; def = 700.0;
    } else if (id == FL_DAW_PARAM_BPM) {
        lo = 40.0; hi = 240.0; def = 120.0;
    }
    if (out_min) *out_min = lo;
    if (out_max) *out_max = hi;
    if (out_def) *out_def = def;
}

const char *fl_daw_param_name(uint32_t id)
{
    static const char *const NAMES[FL_DAW_PARAM_COUNT] = {
        "Macro 1 (CC56)", "Macro 2 (CC57)", "Macro 3 (CC58)", "Macro 4 (CC59)",
        "Macro 5 (CC60)", "Macro 6 (CC61)", "Macro 7 (CC62)", "Macro 8 (CC63)",
        "Active Track", "Engine", "Master Level", "Tempo BPM"
    };
    return id < FL_DAW_PARAM_COUNT ? NAMES[id] : "Unknown";
}

/* ---- State serialization (.f11 project + DAW macro trailer, or raw .f11) ---- */
typedef struct {
    char     magic[4];   /* "F11D" */
    uint32_t f11_bytes;
    int8_t   mac[NTRK][8];
    uint32_t master_adc;
} fl_daw_state_hdr_t;

uint32_t fl_daw_state_max_bytes(void)
{
    return (uint32_t)(sizeof(project_store_t) + sizeof(fl_daw_state_hdr_t) + 64u);
}

uint32_t fl_daw_state_save_f11(fl_daw_t *ctx, uint8_t *out_buf, uint32_t cap)
{
    uint32_t f11_len;
    fl_daw_state_hdr_t hdr;
    if (!ctx || !out_buf)
        return 0u;
    project_capture(&proj_scratch);
    str_cpy(proj_scratch.name, "DAW", PROJ_NAME_LEN);
    if (!proj_pack(&proj_wire, &proj_scratch))
        return 0u;
    f11_len = proj_store_bytes(&proj_wire);
    if ((uint32_t)sizeof(hdr) + f11_len > cap)
        return 0u;
    memcpy(hdr.magic, "F11D", 4u);
    hdr.f11_bytes = f11_len;
    memcpy(hdr.mac, ul_mac_v, sizeof hdr.mac);
    hdr.master_adc = daw_master_adc;
    memcpy(out_buf, &hdr, sizeof hdr);
    memcpy(out_buf + sizeof hdr, &proj_wire, f11_len);
    return (uint32_t)sizeof(hdr) + f11_len;
}

int fl_daw_state_load_f11(fl_daw_t *ctx, const uint8_t *buf, uint32_t len)
{
    fl_daw_state_hdr_t hdr;
    if (!ctx || !buf || len < 16u)
        return 0;
    if (len >= sizeof(hdr) && memcmp(buf, "F11D", 4u) == 0) {
        memcpy(&hdr, buf, sizeof hdr);
        if (hdr.f11_bytes == 0u || sizeof(hdr) + hdr.f11_bytes > len)
            return 0;
        if (!proj_import(&proj_scratch, buf + sizeof hdr, (int)hdr.f11_bytes))
            return 0;
        if (project_restore_runtime(&proj_scratch) != 0)
            return 0;
        memcpy(ul_mac_v, hdr.mac, sizeof ul_mac_v);
        daw_master_adc = hdr.master_adc <= 1023u ? hdr.master_adc : 700u;
        master_boot();
        ui.force = 1;
        return 1;
    }
    /* Also accept raw FUNB (.f11) bytes directly */
    if (!proj_import(&proj_scratch, buf, (int)len))
        return 0;
    if (project_restore_runtime(&proj_scratch) != 0)
        return 0;
    ui.force = 1;
    return 1;
}

uint32_t fl_daw_preset_save_u1p(fl_daw_t *ctx, const char *name, uint8_t *out_buf, uint32_t cap)
{
    ul_ulp1_rec_t rec;
    uint32_t n;
    if (!ctx || !out_buf || cap < sizeof rec)
        return 0u;
    n = ul_ulp1_pack(TSEL, name ? name : "DAWPRESET", &rec);
    if (n > cap)
        return 0u;
    memcpy(out_buf, &rec, n);
    return n;
}

int fl_daw_preset_load_u1p(fl_daw_t *ctx, const uint8_t *buf, uint32_t len)
{
    ul_ulp1_rec_t rec;
    if (!ctx || !buf || len < sizeof rec)
        return 0;
    memcpy(&rec, buf, sizeof rec);
    return ul_ulp1_apply(TSEL, &rec);
}

int fl_daw_render_fb(fl_daw_t *ctx, int width, int height, uint16_t *out_rgb565)
{
    if (!ctx || !out_rgb565)
        return 0;
    ctx->fb_requested = 1u;
    if (ctx->fb_dirty || ui.force || daw_draws == 0u) {
        ui.force = 1;
        ui_draw();
        ctx->fb_dirty = 0u;
    }
    if (width == 480 && height == 360) {
        memcpy(out_rgb565, daw_fb, 480u * 360u * sizeof(uint16_t));
        return 1;
    }
    if (width == 240 && height == 180) {
        int y, x;
        for (y = 0; y < 180; y++) {
            const uint16_t *src = &daw_fb[(uint32_t)(y * 2) * 480u];
            uint16_t *dst = &out_rgb565[y * 240];
            for (x = 0; x < 240; x++)
                dst[x] = src[x * 2];
        }
        return 1;
    }
    return 0;
}

uint32_t fl_daw_active_engine(const fl_daw_t *ctx)
{
    (void)ctx;
    return trk[song.sel % NTRK].eng_req % NENGINES;
}

uint32_t fl_daw_active_track(const fl_daw_t *ctx)
{
    (void)ctx;
    return song.sel % NTRK;
}

uint32_t fl_daw_engine_count(void) { return NENGINES; }
double fl_daw_sample_rate(const fl_daw_t *ctx) { return ctx ? ctx->host_sr : (double)FS; }
uint32_t fl_daw_mc_workers(void) { return fl_mc_workers(); }
