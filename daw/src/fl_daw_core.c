/* SPDX-License-Identifier: GPL-3.0-only
 * Shared native C core for FrankenLucca Unleashed DAW plugins (CLAP / LV2 / VST3).
 * Compiles Felucca Unleashed firmware natively in C/C++ with zero Emscripten
 * dependency: 44.1 kHz DSP, 4-point Lagrange host-rate resampler, multi-core worker pool,
 * MIDI IN, 8 Macro CCs (56..63), SysEx ED_CRV 112-115 dispatch, .f11/.u1p serialization,
 * and lazy 240x180 / 480x360 / 800x600 RGB565 framebuffer hook. */

#if defined(__linux__) && !defined(_GNU_SOURCE)
#  define _GNU_SOURCE
#endif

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
#include <stdbool.h>
#include "libMTSClient.h"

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
#  define FELUCCA_VERSION "v5.71"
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

/* ---- Panel, LEDs, & 800x600 Screen ---- */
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
#define DAW_CUSTOM_INPUT 1
static uint32_t daw_btn_edges, daw_btn_released, daw_note_edges;
static int32_t  daw_enc_accum[7];
static uint32_t fm1_input_edges(uint32_t *released)
{
    uint32_t p = daw_btn_edges;
    daw_btn_edges = 0u;
    if (released) {
        *released = daw_btn_released;
        daw_btn_released = 0u;
    }
    return p;
}
static uint32_t fm1_input_note_edges(void)
{
    uint32_t n = daw_note_edges;
    daw_note_edges = 0u;
    return n;
}
static int32_t fm1_enc_take(uint32_t e)
{
    int32_t v;
    if (e >= 7u) return 0;
    v = daw_enc_accum[e];
    daw_enc_accum[e] = 0;
    return v;
}
static void fm1_input_init(void) {}
static void fm1_input_tick(void) {}
static void fm1_wdt_feed(void) { fm1_ms++; }
static void fm1_irq_off(void) {}
static void fm1_irq_on(void) {}

static uint32_t daw_fb_w = FL_DAW_FB_MAX_W, daw_fb_h = FL_DAW_FB_MAX_H;
static uint16_t daw_fb[FL_DAW_FB_MAX_W * FL_DAW_FB_MAX_H];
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
#if FELUCCA_FM1_CPU1
static uint8_t fm1_cpu1_on, fm1_cpu1_gave_up;
static void fm1_cpu1_stop(void) {}
static int fm1_cpu1_start(void) { return -1; }
#endif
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
#ifdef _WIN32
    CRITICAL_SECTION lock;
#else
    pthread_mutex_t  lock;
#endif
    int      lock_inited;
    uint32_t sound_gen;
    uint16_t pitch_bend;
    float    last_rms_l;
    float    last_rms_r;
    /* 44.1 kHz ring buffer */
    float    ring_l[DAW_RING_FRAMES];
    float    ring_r[DAW_RING_FRAMES];
    float    ring_hoa2[9][DAW_RING_FRAMES];
    uint32_t ring_w;
    uint32_t ring_r_idx;
    uint32_t samples_due;
    uint32_t last_ui_ms;
    /* 4-point Lagrange resampler state (bypassed when host_sr == 44100 Hz) */
    double   resamp_phase;
    double   ain_resamp_phase;
    float    hist_l[4];
    float    hist_r[4];
    float    hist_hoa2[9][4];
    /* Last block's resampled 9-ch ACN/SN3D Ambisonics output (synced with fl_daw_process) */
    float    ambi_out[9][4096];
    uint32_t ambi_out_n;
    int      resamp_primed;
    uint8_t  fb_requested;
    uint8_t  fb_dirty;
    uint8_t  audio_clock_seen;
    /* Outgoing SysEx message queue */
    uint8_t  sx_msgs[DAW_SYSEX_SLOTS][DAW_SYSEX_MAX];
    uint32_t sx_lens[DAW_SYSEX_SLOTS];
    uint32_t sx_w;
    uint32_t sx_r;
    uint8_t  sx_cur[DAW_SYSEX_MAX];
    uint32_t sx_cur_len;
    int      sx_collecting;
    /* ODDSound MTS-ESP (0BSD) client handle */
    MTSClient *mts_client;
};

static struct fl_daw_ctx g_daw_singleton;
#ifdef _WIN32
static volatile LONG g_daw_in_use = 0;
#else
static volatile int g_daw_in_use = 0;
#endif
static int g_daw_mc_refs = 0;

static void daw_lock_init(fl_daw_t *ctx)
{
    if (!ctx || ctx->lock_inited) return;
#ifdef _WIN32
    InitializeCriticalSection(&ctx->lock);
#else
    pthread_mutex_init(&ctx->lock, NULL);
#endif
    ctx->lock_inited = 1;
}

static void daw_lock_destroy(fl_daw_t *ctx)
{
    if (!ctx || !ctx->lock_inited) return;
#ifdef _WIN32
    DeleteCriticalSection(&ctx->lock);
#else
    pthread_mutex_destroy(&ctx->lock);
#endif
    ctx->lock_inited = 0;
}

static inline void daw_lock(fl_daw_t *ctx)
{
    if (!ctx || !ctx->lock_inited) return;
#ifdef _WIN32
    EnterCriticalSection(&ctx->lock);
#else
    pthread_mutex_lock(&ctx->lock);
#endif
}

static inline int daw_trylock(fl_daw_t *ctx)
{
    if (!ctx || !ctx->lock_inited) return 1;
#ifdef _WIN32
    return TryEnterCriticalSection(&ctx->lock) != 0 ? 1 : 0;
#else
    return pthread_mutex_trylock(&ctx->lock) == 0 ? 1 : 0;
#endif
}

static inline void daw_unlock(fl_daw_t *ctx)
{
    if (!ctx || !ctx->lock_inited) return;
#ifdef _WIN32
    LeaveCriticalSection(&ctx->lock);
#else
    pthread_mutex_unlock(&ctx->lock);
#endif
}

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
#ifdef UNLEASHED_UL_AMBI_VBAP_H
                {
                    uint32_t ac;
                    for (ac = 0u; ac < 9u; ac++)
                        ctx->ring_hoa2[ac][idx] = (k < UL_FOA_BUS_MAX) ? ul_hoa2_bus[ac][k] : 0.0f;
                }
#endif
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
#ifdef UNLEASHED_UL_AMBI_VBAP_H
                {
                    uint32_t ac;
                    for (ac = 0u; ac < 9u; ac++)
                        ctx->ring_hoa2[ac][idx] = (k < UL_FOA_BUS_MAX) ? ul_hoa2_bus[ac][k] : 0.0f;
                }
#endif
            }
        }
        daw_half ^= 1u;
    }
    if (fm1_ms - ctx->last_ui_ms >= 15u) {
        ctx->last_ui_ms = fm1_ms;
        fs1_poll_tick();
        master_poll();
        settings_poll();
        if (ctx->fb_requested || daw_btn_edges || daw_enc_accum[0] || daw_enc_accum[1] ||
            daw_enc_accum[2] || daw_enc_accum[3] || daw_enc_accum[4] || daw_enc_accum[5] || daw_enc_accum[6])
            ui_input();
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

static void daw_pop_44k_hoa(fl_daw_t *ctx, float *l, float *r, float hoa_out[9])
{
    uint32_t ac;
    while (ctx->ring_w - ctx->ring_r_idx < 1u)
        daw_step_ms(ctx);
    uint32_t idx = ctx->ring_r_idx++ % DAW_RING_FRAMES;
    *l = ctx->ring_l[idx];
    *r = ctx->ring_r[idx];
    for (ac = 0u; ac < 9u; ac++)
        hoa_out[ac] = ctx->ring_hoa2[ac][idx];
}

static void daw_boot_firmware(fl_daw_t *ctx)
{
    uint32_t s;
    for (s = 0u; s < FL_USERDSP_MAX_SLOTS; s++)
        fl_userdsp_wasm_unload(s);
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
    daw_btn_edges = daw_btn_released = daw_note_edges = 0u;
    memset(daw_enc_accum, 0, sizeof daw_enc_accum);
    ctx->pitch_bend = 8192u;
    ctx->sound_gen = 1u;
    ctx->last_rms_l = 0.0f;
    ctx->last_rms_r = 0.0f;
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
    ul_lay.host_w = FL_DAW_FB_MAX_W;
    ul_lay.host_h = FL_DAW_FB_MAX_H;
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
#ifdef _WIN32
    if (InterlockedCompareExchange(&g_daw_in_use, 1, 0) != 0)
        return NULL;
#else
    int expected = 0;
    if (!__atomic_compare_exchange_n(&g_daw_in_use, &expected, 1, 0, __ATOMIC_ACQ_REL, __ATOMIC_ACQUIRE))
        return NULL;
#endif
    if (g_daw_mc_refs++ == 0)
        fl_mc_init();
    memset(&g_daw_singleton, 0, sizeof g_daw_singleton);
    daw_lock_init(&g_daw_singleton);
    g_daw_singleton.host_sr = (host_sample_rate > 1000.0) ? host_sample_rate : (double)FS;
    g_daw_singleton.mts_client = MTS_RegisterClient();
    daw_boot_firmware(&g_daw_singleton);
    return &g_daw_singleton;
}

void fl_daw_destroy(fl_daw_t *ctx)
{
    uint32_t s;
    if (!ctx || ctx != &g_daw_singleton || !g_daw_in_use)
        return;
    daw_lock(ctx);
    for (s = 0u; s < FL_USERDSP_MAX_SLOTS; s++)
        fl_userdsp_wasm_unload(s);
    if (ctx->mts_client) {
        MTS_DeregisterClient(ctx->mts_client);
        ctx->mts_client = NULL;
    }
    ul_mts_esp_clear();
    daw_unlock(ctx);
    daw_lock_destroy(ctx);
    if (g_daw_mc_refs > 0 && --g_daw_mc_refs == 0)
        fl_mc_shutdown();
#ifdef _WIN32
    InterlockedExchange(&g_daw_in_use, 0);
#else
    __atomic_store_n(&g_daw_in_use, 0, __ATOMIC_RELEASE);
#endif
}

void fl_daw_activate(fl_daw_t *ctx, double host_sample_rate)
{
    if (!ctx)
        return;
    daw_lock(ctx);
    ctx->host_sr = (host_sample_rate > 1000.0) ? host_sample_rate : (double)FS;
    ctx->active = 1u;
    ctx->audio_clock_seen = 0u;
    ctx->resamp_phase = 0.0;
    ctx->ain_resamp_phase = 0.0;
    ctx->resamp_primed = 0;
    daw_unlock(ctx);
}

void fl_daw_deactivate(fl_daw_t *ctx)
{
    if (!ctx)
        return;
    daw_lock(ctx);
    ctx->active = 0u;
    ctx->audio_clock_seen = 0u;
    daw_unlock(ctx);
}

void fl_daw_reset(fl_daw_t *ctx)
{
    uint32_t i;
    if (!ctx)
        return;
    daw_lock(ctx);
    for (i = 0; i < NTRK; i++)
        trk_all_off(&trk[i]);
    panic_req = (1u << NTRK) - 1u;
    ctx->ring_w = ctx->ring_r_idx = 0;
    ctx->samples_due = 0;
    ctx->resamp_phase = 0.0;
    ctx->ain_resamp_phase = 0.0;
    ctx->resamp_primed = 0;
    daw_unlock(ctx);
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
    if (!ctx || (!in_l && !in_r) || frames == 0u)
        return;
    if (!daw_trylock(ctx))
        return;
    if (!ctx->active) {
        daw_unlock(ctx);
        return;
    }
#if FELUCCA_UNLEASHED
    ul_voc_ext_active_frames = 22050u;
#endif
    if (fabs(ctx->host_sr - (double)FS) < 0.5) {
        for (i = 0u; i < frames; i++)
            daw_ain_push_f32_sample(daw_ain_mono(in_l, in_r, i));
        daw_unlock(ctx);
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
    daw_unlock(ctx);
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

static void daw_process_external_userdsp(fl_daw_t *ctx, float *out_l, float *out_r, uint32_t frames)
{
#if defined(FL_USERDSP_WASM) && FL_USERDSP_WASM
    uint32_t s;
    int sr = (int)llround(ctx->host_sr > 1000.0 ? ctx->host_sr : (double)FS);
    float bpm = (float)clamp(song.g[G_BPM], 40, 240);
    int playing = song.playing ? 1 : 0;
    for (s = 0u; s < FL_USERDSP_MAX_SLOTS; s++) {
        if (!fl_userdsp_wasm_is_loaded(s) || fl_userdsp_wasm_is_bypassed(s))
            continue;
        if (s < NTRK && eng_idx(trk[s].engine) == ENGI_USERDSP && !part_off(s))
            continue; /* Rendered at 44.1 kHz inside eng_userdsp.c */
        fl_userdsp_wasm_set_sample_rate(s, sr);
        fl_userdsp_wasm_set_transport(s, bpm, playing, 0.0f);
        fl_userdsp_wasm_process(s, out_l, out_r, frames);
    }
#else
    (void)ctx; (void)out_l; (void)out_r; (void)frames;
#endif
}

void fl_daw_process(fl_daw_t *ctx, float *out_l, float *out_r, uint32_t frames)
{
    uint32_t i;
    if (!ctx || !out_l || !out_r || frames == 0u)
        return;
    if (!daw_trylock(ctx)) {
        memset(out_l, 0, (size_t)frames * sizeof(float));
        memset(out_r, 0, (size_t)frames * sizeof(float));
        ctx->ambi_out_n = 0u;
        return;
    }
    if (!ctx->active) {
        memset(out_l, 0, (size_t)frames * sizeof(float));
        memset(out_r, 0, (size_t)frames * sizeof(float));
        ctx->ambi_out_n = 0u;
        ctx->last_rms_l = 0.0f;
        ctx->last_rms_r = 0.0f;
        daw_unlock(ctx);
        return;
    }
    ctx->audio_clock_seen = 1u;
    if (ctx->mts_client && MTS_HasMaster(ctx->mts_client)) {
        uint32_t nt;
        for (nt = 0u; nt < 128u; nt++) {
            double semi = MTS_RetuningInSemitones(ctx->mts_client, (char)nt, -1);
            ul_mts_esp_set_note(nt, (int32_t)llround(semi * 1000.0));
        }
        ul_mts_esp_set_active(1);
    } else if (ul_mts_esp_active && ctx->mts_client) {
        /* Leave explicit test override intact only if no client registered */
        ul_mts_esp_set_active(0);
    }
    /* Fast-path at native 44100 Hz */
    if (fabs(ctx->host_sr - (double)FS) < 0.5) {
        uint32_t ac;
        float htmp[9];
        ctx->ambi_out_n = frames < 4096u ? frames : 4096u;
        for (i = 0; i < frames; i++) {
            daw_pop_44k_hoa(ctx, &out_l[i], &out_r[i], htmp);
            if (i < 4096u)
                for (ac = 0u; ac < 9u; ac++) ctx->ambi_out[ac][i] = htmp[ac];
        }
        daw_process_external_userdsp(ctx, out_l, out_r, frames);
    } else {
        /* 4-point Lagrange resampler for non-44100 Hz DAW hosts (stereo + 9-ch HOA2) */
        const double step = (double)FS / ctx->host_sr;
        uint32_t ac;
        float htmp[9];
        ctx->ambi_out_n = frames < 4096u ? frames : 4096u;
        if (!ctx->resamp_primed) {
            ctx->hist_l[0] = 0.0f;
            ctx->hist_r[0] = 0.0f;
            for (ac = 0u; ac < 9u; ac++) ctx->hist_hoa2[ac][0] = 0.0f;
            daw_pop_44k_hoa(ctx, &ctx->hist_l[1], &ctx->hist_r[1], htmp);
            for (ac = 0u; ac < 9u; ac++) ctx->hist_hoa2[ac][1] = htmp[ac];
            daw_pop_44k_hoa(ctx, &ctx->hist_l[2], &ctx->hist_r[2], htmp);
            for (ac = 0u; ac < 9u; ac++) ctx->hist_hoa2[ac][2] = htmp[ac];
            daw_pop_44k_hoa(ctx, &ctx->hist_l[3], &ctx->hist_r[3], htmp);
            for (ac = 0u; ac < 9u; ac++) ctx->hist_hoa2[ac][3] = htmp[ac];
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
                for (ac = 0u; ac < 9u; ac++) {
                    ctx->hist_hoa2[ac][0] = ctx->hist_hoa2[ac][1];
                    ctx->hist_hoa2[ac][1] = ctx->hist_hoa2[ac][2];
                    ctx->hist_hoa2[ac][2] = ctx->hist_hoa2[ac][3];
                }
                daw_pop_44k_hoa(ctx, &ctx->hist_l[3], &ctx->hist_r[3], htmp);
                for (ac = 0u; ac < 9u; ac++) ctx->hist_hoa2[ac][3] = htmp[ac];
                ctx->resamp_phase -= 1.0;
            }
            float t = (float)ctx->resamp_phase;
            out_l[i] = daw_lagrange4(ctx->hist_l[0], ctx->hist_l[1], ctx->hist_l[2], ctx->hist_l[3], t);
            out_r[i] = daw_lagrange4(ctx->hist_r[0], ctx->hist_r[1], ctx->hist_r[2], ctx->hist_r[3], t);
            if (i < 4096u) {
                for (ac = 0u; ac < 9u; ac++)
                    ctx->ambi_out[ac][i] = daw_lagrange4(ctx->hist_hoa2[ac][0], ctx->hist_hoa2[ac][1],
                                                         ctx->hist_hoa2[ac][2], ctx->hist_hoa2[ac][3], t);
            }
            ctx->resamp_phase += step;
        }
        daw_process_external_userdsp(ctx, out_l, out_r, frames);
    }
    {
        double sl = 0.0, sr = 0.0;
        for (i = 0; i < frames; i++) {
            sl += (double)out_l[i] * (double)out_l[i];
            sr += (double)out_r[i] * (double)out_r[i];
        }
        ctx->last_rms_l = (float)sqrt(sl / (double)frames);
        ctx->last_rms_r = (float)sqrt(sr / (double)frames);
    }
    daw_unlock(ctx);
}

void fl_daw_midi_msg(fl_daw_t *ctx, uint8_t status, uint8_t d1, uint8_t d2)
{
    uint32_t pkt;
    if (!ctx || status < 0x80u)
        return;
    daw_lock(ctx);
#if defined(FL_USERDSP_WASM) && FL_USERDSP_WASM
    if (status >= 0xF8u) {
        uint32_t s;
        for (s = 0u; s < FL_USERDSP_MAX_SLOTS; s++) {
            if (fl_userdsp_wasm_is_loaded(s))
                fl_userdsp_wasm_push_midi(s, status, d1, d2);
        }
    } else if (status < 0xF0u) {
        uint32_t s = song.sel % NTRK;
        if (fl_userdsp_wasm_is_loaded(s) && eng_idx(trk[s].eng_req) != ENGI_USERDSP)
            fl_userdsp_wasm_push_midi(s, status, d1, d2);
    }
#endif
    if (status < 0xF0u) {
        pkt = ((uint32_t)(status >> 4)) | ((uint32_t)status << 8) |
              ((uint32_t)(d1 & 0x7Fu) << 16) | ((uint32_t)(d2 & 0x7Fu) << 24);
        (void)midi_enqueue(pkt, 1u);
    }
    daw_unlock(ctx);
}

void fl_daw_sysex_in(fl_daw_t *ctx, const uint8_t *data, uint32_t len)
{
    uint32_t i;
    if (!ctx || !data || len == 0u)
        return;
    daw_lock(ctx);
    /* Feed framed SysEx (ensure F0 .. F7 framing) */
    if (data[0] != 0xF0u)
        sysex_byte(0xF0u);
    for (i = 0; i < len; i++)
        sysex_byte(data[i]);
    if (data[len - 1u] != 0xF7u)
        sysex_byte(0xF7u);
    if (ctx->mts_client)
        MTS_ParseMIDIDataU(ctx->mts_client, data, (int)len);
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
    ctx->fb_dirty = 1u;
    daw_unlock(ctx);
}

uint32_t fl_daw_peek_sysex_len(const fl_daw_t *ctx)
{
    if (!ctx)
        return 0u;
    fl_daw_t *mctx = (fl_daw_t *)ctx;
    daw_lock(mctx);
    uint32_t len = (mctx->sx_r == mctx->sx_w) ? 0u : mctx->sx_lens[mctx->sx_r % DAW_SYSEX_SLOTS];
    daw_unlock(mctx);
    return len;
}

uint32_t fl_daw_pop_sysex(fl_daw_t *ctx, uint8_t *out_buf, uint32_t max_len)
{
    if (!ctx || !out_buf)
        return 0u;
    daw_lock(ctx);
    if (ctx->sx_r == ctx->sx_w) {
        daw_unlock(ctx);
        return 0u;
    }
    uint32_t slot = ctx->sx_r % DAW_SYSEX_SLOTS;
    uint32_t n = ctx->sx_lens[slot];
    if (n > max_len) {
        daw_unlock(ctx);
        return 0u;
    }
    ctx->sx_r++;
    memcpy(out_buf, ctx->sx_msgs[slot], n);
    daw_unlock(ctx);
    return n;
}

double fl_daw_get_param(const fl_daw_t *ctx, uint32_t id)
{
    uint32_t ti;
    double val = 0.0;
    if (!ctx) return 0.0;
    daw_lock((fl_daw_t *)ctx);
    ti = song.sel % NTRK;
    if (id <= FL_DAW_PARAM_MACRO7) {
        val = (double)ul_mac_v[ti][id];
    } else {
        switch (id) {
        case FL_DAW_PARAM_TRACK:  val = (double)(song.sel % NTRK); break;
        case FL_DAW_PARAM_ENGINE: val = (double)(trk[ti].eng_req % NENGINES); break;
        case FL_DAW_PARAM_MASTER: val = (double)daw_master_adc; break;
        case FL_DAW_PARAM_BPM:    val = (double)clamp(song.g[G_BPM], 40, 240); break;
        default:                  val = 0.0; break;
        }
    }
    daw_unlock((fl_daw_t *)ctx);
    return val;
}

void fl_daw_set_param(fl_daw_t *ctx, uint32_t id, double val)
{
    if (!ctx) return;
    daw_lock(ctx);
    uint32_t ti = song.sel % NTRK;
    if (id <= FL_DAW_PARAM_MACRO7) {
        int32_t v = (int32_t)llround(val);
        if (v < -100) v = -100;
        if (v > 100) v = 100;
        ul_mac_v[ti][id] = (int8_t)v;
        ui.force = 1;
        ctx->fb_dirty = 1u;
        daw_unlock(ctx);
        return;
    }
    switch (id) {
    case FL_DAW_PARAM_TRACK: {
        uint32_t tr = (uint32_t)clamp((int32_t)llround(val), 0, (int32_t)NTRK - 1);
        track_select(tr);
        ui.force = 1;
        ctx->fb_dirty = 1u;
        break;
    }
    case FL_DAW_PARAM_ENGINE: {
        uint32_t eng = (uint32_t)clamp((int32_t)llround(val), 0, (int32_t)NENGINES - 1);
        if (eng_ok(eng)) {
            set_engine(eng);
            ctx->sound_gen++;
            ui.force = 1;
            ctx->fb_dirty = 1u;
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
        ctx->fb_dirty = 1u;
        break;
    }
    case FL_DAW_PARAM_BPM: {
        int32_t bpm = (int32_t)llround(val);
        song.g[G_BPM] = (int16_t)clamp(bpm, 40, 240);
        ui.force = 1;
        ctx->fb_dirty = 1u;
        break;
    }
    default:
        break;
    }
    daw_unlock(ctx);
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
    daw_lock(ctx);
    project_capture(&proj_scratch);
    str_cpy(proj_scratch.name, "DAW", PROJ_NAME_LEN);
    if (!proj_pack(&proj_wire, &proj_scratch)) {
        daw_unlock(ctx);
        return 0u;
    }
    f11_len = proj_store_bytes(&proj_wire);
    if ((uint32_t)sizeof(hdr) + f11_len > cap) {
        daw_unlock(ctx);
        return 0u;
    }
    memcpy(hdr.magic, "F11D", 4u);
    hdr.f11_bytes = f11_len;
    memcpy(hdr.mac, ul_mac_v, sizeof hdr.mac);
    hdr.master_adc = daw_master_adc;
    memcpy(out_buf, &hdr, sizeof hdr);
    memcpy(out_buf + sizeof hdr, &proj_wire, f11_len);
    daw_unlock(ctx);
    return (uint32_t)sizeof(hdr) + f11_len;
}

int fl_daw_state_load_f11(fl_daw_t *ctx, const uint8_t *buf, uint32_t len)
{
    fl_daw_state_hdr_t hdr;
    if (!ctx || !buf || len < 16u)
        return 0;
    daw_lock(ctx);
    if (len >= sizeof(hdr) && memcmp(buf, "F11D", 4u) == 0) {
        memcpy(&hdr, buf, sizeof hdr);
        if (hdr.f11_bytes == 0u || sizeof(hdr) + hdr.f11_bytes > len) {
            daw_unlock(ctx);
            return 0;
        }
        if (!proj_import(&proj_scratch, buf + sizeof hdr, (int)hdr.f11_bytes) ||
            project_restore_runtime(&proj_scratch) != 0) {
            daw_unlock(ctx);
            return 0;
        }
        memcpy(ul_mac_v, hdr.mac, sizeof ul_mac_v);
        daw_master_adc = hdr.master_adc <= 1023u ? hdr.master_adc : 700u;
        master_boot();
        ui.force = 1;
        daw_unlock(ctx);
        return 1;
    }
    /* Also accept raw FUNB (.f11) bytes directly */
    if (!proj_import(&proj_scratch, buf, (int)len) ||
        project_restore_runtime(&proj_scratch) != 0) {
        daw_unlock(ctx);
        return 0;
    }
    ui.force = 1;
    daw_unlock(ctx);
    return 1;
}

uint32_t fl_daw_preset_save_u1p(fl_daw_t *ctx, const char *name, uint8_t *out_buf, uint32_t cap)
{
    ul_ulp1_rec_t rec;
    uint32_t n;
    if (!ctx || !out_buf || cap < sizeof rec)
        return 0u;
    daw_lock(ctx);
    n = ul_ulp1_pack(TSEL, name ? name : "DAWPRESET", &rec);
    daw_unlock(ctx);
    if (n > cap)
        return 0u;
    memcpy(out_buf, &rec, n);
    return n;
}

int fl_daw_preset_load_u1p(fl_daw_t *ctx, const uint8_t *buf, uint32_t len)
{
    ul_ulp1_rec_t rec;
    int ok;
    if (!ctx || !buf || len < sizeof rec)
        return 0;
    memcpy(&rec, buf, sizeof rec);
    daw_lock(ctx);
    ok = ul_ulp1_apply(TSEL, &rec);
    daw_unlock(ctx);
    return ok;
}

int fl_daw_render_fb(fl_daw_t *ctx, int width, int height, uint16_t *out_rgb565)
{
    if (!ctx || !out_rgb565)
        return 0;
    daw_lock(ctx);
    ctx->fb_requested = 1u;
    if (ctx->fb_dirty || ui.force || daw_draws == 0u) {
        ui.force = 1;
        ui_draw();
        ctx->fb_dirty = 0u;
    }
    if (width == (int)daw_fb_w && height == (int)daw_fb_h) {
        memcpy(out_rgb565, daw_fb, (size_t)daw_fb_w * daw_fb_h * sizeof(uint16_t));
        daw_unlock(ctx);
        return 1;
    }
    if ((width == 480 && height == 360) || (width == 240 && height == 180)) {
        int y, x;
        uint32_t sw = daw_fb_w, sh = daw_fb_h;
        for (y = 0; y < height; y++) {
            uint32_t sy = ((uint32_t)y * sh) / (uint32_t)height;
            const uint16_t *src = &daw_fb[sy * sw];
            uint16_t *dst = &out_rgb565[y * width];
            for (x = 0; x < width; x++) {
                uint32_t sx = ((uint32_t)x * sw) / (uint32_t)width;
                dst[x] = src[sx];
            }
        }
        daw_unlock(ctx);
        return 1;
    }
    daw_unlock(ctx);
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

/* ---- User DSP (.wasm) 3-ABI Bridge ---- */
static uint32_t daw_userdsp_slot(const fl_daw_t *ctx)
{
    (void)ctx;
    return (uint32_t)(song.sel % NTRK) % FL_USERDSP_MAX_SLOTS;
}

int fl_daw_userdsp_load(fl_daw_t *ctx, const char *path, char *err, uint32_t err_cap)
{
    uint32_t slot;
    int sr, ok;
    if (!ctx) return 0;
    daw_lock(ctx);
    slot = daw_userdsp_slot(ctx);
    sr = (eng_idx(trk[slot % NTRK].eng_req) == ENGI_USERDSP)
        ? (int)FS
        : (int)llround(ctx->host_sr > 1000.0 ? ctx->host_sr : (double)FS);
    fl_userdsp_wasm_set_sample_rate(slot, sr);
    ok = fl_userdsp_wasm_load_file(slot, path, err, err_cap);
    daw_unlock(ctx);
    return ok;
}

int fl_daw_userdsp_load_bytes(fl_daw_t *ctx, const uint8_t *bytes, uint32_t len,
                              const char *label, const char *meta_json,
                              char *err, uint32_t err_cap)
{
    uint32_t slot;
    int sr, ok;
    if (!ctx) return 0;
    daw_lock(ctx);
    slot = daw_userdsp_slot(ctx);
    sr = (eng_idx(trk[slot % NTRK].eng_req) == ENGI_USERDSP)
        ? (int)FS
        : (int)llround(ctx->host_sr > 1000.0 ? ctx->host_sr : (double)FS);
    fl_userdsp_wasm_set_sample_rate(slot, sr);
    ok = fl_userdsp_wasm_load_bytes(slot, bytes, len, label, meta_json, err, err_cap);
    daw_unlock(ctx);
    return ok;
}

void fl_daw_userdsp_unload(fl_daw_t *ctx)
{
    if (!ctx) return;
    daw_lock(ctx);
    fl_userdsp_wasm_unload(daw_userdsp_slot(ctx));
    daw_unlock(ctx);
}

int fl_daw_userdsp_is_loaded(const fl_daw_t *ctx)
{
    return ctx ? fl_userdsp_wasm_is_loaded(daw_userdsp_slot(ctx)) : 0;
}

int fl_daw_userdsp_abi(const fl_daw_t *ctx)
{
    return ctx ? fl_userdsp_wasm_abi(daw_userdsp_slot(ctx)) : FL_DAW_USERDSP_ABI_NONE;
}

void fl_daw_userdsp_set_param(fl_daw_t *ctx, int idx, float v01)
{
    if (!ctx) return;
    fl_userdsp_wasm_set_param(daw_userdsp_slot(ctx), idx, v01);
}

float fl_daw_userdsp_get_param(const fl_daw_t *ctx, int idx)
{
    return ctx ? fl_userdsp_wasm_get_param(daw_userdsp_slot(ctx), idx) : 0.0f;
}

void fl_daw_userdsp_set_bypass(fl_daw_t *ctx, int bypass)
{
    if (!ctx) return;
    fl_userdsp_wasm_set_bypass(daw_userdsp_slot(ctx), bypass);
}

void fl_daw_userdsp_set_mode(fl_daw_t *ctx, int mode)
{
    if (!ctx) return;
    fl_userdsp_wasm_set_mode(daw_userdsp_slot(ctx), mode);
}

void fl_daw_userdsp_set_midi_config(fl_daw_t *ctx, int channel_mode, int poly_voices, float dry_wet)
{
    if (!ctx) return;
    uint32_t slot = daw_userdsp_slot(ctx);
    fl_userdsp_wasm_set_channel_filter(slot, channel_mode);
    fl_userdsp_wasm_set_poly_voices(slot, poly_voices);
    fl_userdsp_wasm_set_dry_wet(slot, dry_wet);
}

void fl_daw_userdsp_set_mpe_bend_range(fl_daw_t *ctx, int semis)
{
    if (!ctx) return;
    fl_userdsp_wasm_set_mpe_bend_range(daw_userdsp_slot(ctx), semis);
}

void fl_daw_userdsp_set_param_cc(fl_daw_t *ctx, int idx, int cc)
{
    if (!ctx) return;
    fl_userdsp_wasm_set_param_cc(daw_userdsp_slot(ctx), idx, cc);
}

void fl_daw_userdsp_midi(fl_daw_t *ctx, uint8_t status, uint8_t d1, uint8_t d2)
{
    if (!ctx) return;
    (void)fl_userdsp_wasm_push_midi(daw_userdsp_slot(ctx), status, d1, d2);
}

int fl_daw_userdsp_status(const fl_daw_t *ctx, char *json_out, uint32_t cap)
{
    if (!ctx) return 0;
    return fl_userdsp_wasm_status_json(daw_userdsp_slot(ctx), json_out, cap);
}

/* ============================================================================
 *  Lote 6: Touch, Hardware Rail Buttons, Encoders, Catalog & Studio Deck API
 * ============================================================================ */

fl_daw_t *fl_daw_active_singleton(void)
{
    return g_daw_in_use ? &g_daw_singleton : NULL;
}

int fl_daw_touch(fl_daw_t *ctx, int kind, int x, int y)
{
    int32_t handled = 0;
    if (!ctx) return 0;
    daw_lock(ctx);
    handled = ul_touch_event(kind, x, y, 0);
    ui.force = 1;
    ctx->fb_dirty = 1u;
    if (handled)
        ui_draw();
    daw_unlock(ctx);
    return handled ? 1 : 0;
}

static uint32_t daw_map_btn_to_fw(int btn_id)
{
    switch (btn_id) {
    case FL_DAW_BTN_FX:    return B_FX;
    case FL_DAW_BTN_SCL:   return B_SCL;
    case FL_DAW_BTN_ENV:   return B_ENV;
    case FL_DAW_BTN_LFO:   return B_LFO;
    case FL_DAW_BTN_EDIT:  return B_EDIT;
    case FL_DAW_BTN_GLO:   return B_GLO;
    case FL_DAW_BTN_HOME:  return B_HOME;
    case FL_DAW_BTN_SAVE:  return B_SAVE;
    case FL_DAW_BTN_ARP:   return B_ARP;
    case FL_DAW_BTN_SEQ:   return B_SEQ;
    case FL_DAW_BTN_PLAY:  return B_PLAY;
    case FL_DAW_BTN_REC:   return B_REC;
    case FL_DAW_BTN_OCTDN: return B_OCTDN;
    case FL_DAW_BTN_OCTUP: return B_OCTUP;
    default:               return NB;
    }
}

void fl_daw_button(fl_daw_t *ctx, int btn_id, int pressed)
{
    uint32_t fw_b = daw_map_btn_to_fw(btn_id);
    if (!ctx || fw_b >= NB)
        return;
    daw_lock(ctx);
    uint32_t bit = 1u << panel.btn[fw_b];
    if (pressed) {
        if (!(fm1_in.buttons & bit))
            daw_btn_edges |= bit;
        fm1_in.buttons |= bit;
    } else {
        if (fm1_in.buttons & bit)
            daw_btn_released |= bit;
        fm1_in.buttons &= ~bit;
    }
    ui_input();
    ui.force = 1;
    ctx->fb_dirty = 1u;
    daw_unlock(ctx);
}

void fl_daw_encoder(fl_daw_t *ctx, int enc_id, int delta)
{
    if (!ctx || enc_id < 0 || enc_id >= FL_DAW_ENC_COUNT || delta == 0)
        return;
    daw_lock(ctx);
    uint32_t idx = panel.enc[enc_id] % 7u;
    daw_enc_accum[idx] += delta * panel.dir[enc_id];
    ui_input();
    ui.force = 1;
    ctx->fb_dirty = 1u;
    daw_unlock(ctx);
}

void fl_daw_ui_tick(fl_daw_t *ctx, uint32_t dt_ms)
{
    if (!ctx) return;
    daw_lock(ctx);
    if (dt_ms == 0u) dt_ms = 16u;
    /* Phase 1B fix: avoid double-clocking fm1_ms/daw_ticks while audio thread is running. */
    if (!ctx->audio_clock_seen) {
        fm1_ms += dt_ms;
        daw_ticks += dt_ms * 1000u * FM1_TICKS_PER_US;
    }
    ctx->audio_clock_seen = 0u;
    fs1_poll_tick();
    master_poll();
    settings_poll();
    ui_input();
    ed_service();
    daw_drain_sysex_tx(ctx);
    if (ctx->fb_requested && (ui.force || ctx->fb_dirty)) {
        ui_draw();
        ctx->fb_dirty = 0u;
    }
    daw_unlock(ctx);
}

void fl_daw_select_track(fl_daw_t *ctx, uint32_t trk_idx)
{
    if (!ctx || trk_idx >= NTRK)
        return;
    daw_lock(ctx);
    if (part_off(trk_idx))
        parts_set_off(trk_idx, 0);
    track_select(trk_idx);
    ui.force = 1;
    ctx->fb_dirty = 1u;
    ctx->sound_gen++;
    daw_unlock(ctx);
}

void fl_daw_select_engine(fl_daw_t *ctx, uint32_t eng_id)
{
    if (!ctx) return;
    daw_lock(ctx);
    uint32_t resolved = ul_engine_resolve_alias((uint8_t)(eng_id % NENGINES));
    if (eng_ok(resolved)) {
        set_engine(resolved);
        ul_browser_reset_filters();
        ui_say("ENG: ", ENGINES[TSEL->eng_req % NENGINES]->name);
        ui.force = 1;
        ctx->fb_dirty = 1u;
        ctx->sound_gen++;
    }
    daw_unlock(ctx);
}

void fl_daw_select_preset(fl_daw_t *ctx, uint32_t eng_id, uint32_t preset_idx)
{
    if (!ctx) return;
    daw_lock(ctx);
    uint32_t resolved = ul_engine_resolve_alias((uint8_t)(eng_id % NENGINES));
    if (eng_ok(resolved)) {
        if ((uint32_t)TSEL->eng_req != resolved)
            set_engine(resolved);
        const engine_t *e = ENGINES[TSEL->eng_req % NENGINES];
        if (e && e->npresets > 0u) {
            if (preset_idx == PRESET_INIT_SLOT) {
                apply_preset_to(TSEL, 0u);
                trk_init_flag[song.sel % NTRK] = 1u;
            } else {
                apply_preset_to(TSEL, preset_idx % e->npresets);
            }
        }
        TSEL->mw = 0u;
        ui.force = 1;
        ctx->fb_dirty = 1u;
        ctx->sound_gen++;
    }
    daw_unlock(ctx);
}

void fl_daw_step_engine(fl_daw_t *ctx, int dir)
{
    if (!ctx || dir == 0) return;
    daw_lock(ctx);
    uint32_t e = ed_crv_step_engine_order(TSEL->eng_req, dir > 0 ? 1 : -1);
    set_engine(e);
    ul_browser_reset_filters();
    ui_say("ENG: ", ENGINES[TSEL->eng_req % NENGINES]->name);
    ui.force = 1;
    ctx->fb_dirty = 1u;
    ctx->sound_gen++;
    daw_unlock(ctx);
}

void fl_daw_step_preset(fl_daw_t *ctx, int dir)
{
    if (!ctx || dir == 0) return;
    daw_lock(ctx);
    eng_list_step(dir > 0 ? 1 : -1);
    TSEL->mw = 0u;
    ui.force = 1;
    ctx->fb_dirty = 1u;
    ctx->sound_gen++;
    daw_unlock(ctx);
}

void fl_daw_panic(fl_daw_t *ctx)
{
    uint32_t i;
    if (!ctx) return;
    daw_lock(ctx);
    for (i = 0; i < NTRK; i++)
        trk_all_off(&trk[i]);
    panic_req = (1u << NTRK) - 1u;
    fx_flush_req = 1;
    ui_message("PANIC: ALL OFF");
    ui.force = 1;
    ctx->fb_dirty = 1u;
    daw_unlock(ctx);
}

void fl_daw_reset_sound(fl_daw_t *ctx)
{
    if (!ctx) return;
    daw_lock(ctx);
    uint32_t ti = song.sel % NTRK;
    (void)ul_reset_apply(ti, 2u);
    trk[ti].mw = 0u;
    ui_message("SOUND RESET");
    ui.force = 1;
    ctx->fb_dirty = 1u;
    ctx->sound_gen++;
    daw_unlock(ctx);
}

void fl_daw_mutate(fl_daw_t *ctx, int sect, int wild, int undo)
{
    if (!ctx) return;
    daw_lock(ctx);
    if (undo) {
        (void)ul_mut_undo();
    } else {
        if (sect >= 0 && sect < (int)UL_MUT_SECT_N)
            ul_mut_sect = (uint8_t)sect;
        ui.mph_pos = 0u;
        ul_ext.mph_wild = wild ? 1u : 0u;
        mph_mutate();
    }
    ui.force = 1;
    ctx->fb_dirty = 1u;
    daw_unlock(ctx);
}

void fl_daw_set_play_stop(fl_daw_t *ctx, int mode)
{
    if (!ctx) return;
    daw_lock(ctx);
    if (mode < 0) {
        if (song.playing || chain_busy() || seq_counting())
            transport_req = 2;
        else
            transport_req = 1;
    } else if (mode == 0) {
        transport_req = 2;
    } else {
        transport_req = 1;
    }
    daw_step_ms(ctx);
    ui.force = 1;
    ctx->fb_dirty = 1u;
    daw_unlock(ctx);
}

void fl_daw_set_rec(fl_daw_t *ctx, int mode)
{
    if (!ctx) return;
    daw_lock(ctx);
    uint32_t bit = 1u << (song.sel % NTRK);
    if (mode < 0)
        song.rec ^= (uint8_t)bit;
    else if (mode == 0)
        song.rec &= (uint8_t)~bit;
    else
        song.rec |= (uint8_t)bit;
    ui.force = 1;
    ctx->fb_dirty = 1u;
    daw_unlock(ctx);
}

void fl_daw_set_arp_latch(fl_daw_t *ctx, int mode)
{
    if (!ctx) return;
    daw_lock(ctx);
    track_t *t = TSEL;
    if (mode < 0)
        t->p[P_AHOLD] = t->p[P_AHOLD] ? 0 : 1;
    else
        t->p[P_AHOLD] = mode ? 1 : 0;
    ui_message(t->p[P_AHOLD] ? "ARP LATCH ON" : "ARP LATCH OFF");
    ui.force = 1;
    ctx->fb_dirty = 1u;
    daw_unlock(ctx);
}

void fl_daw_tap_tempo(fl_daw_t *ctx)
{
    if (!ctx) return;
    daw_lock(ctx);
    glo_tap();
    ui.force = 1;
    ctx->fb_dirty = 1u;
    daw_unlock(ctx);
}

void fl_daw_set_page_nav(fl_daw_t *ctx, int nav_cmd)
{
    if (!ctx) return;
    daw_lock(ctx);
    switch (nav_cmd) {
    case FL_DAW_NAV_HOME:
        if (ui.menu) menu_close();
        if (ui.layer) layer_let_go(0);
        go_home();
        break;
    case FL_DAW_NAV_EDIT:
        if (ui.menu) menu_close();
        open_family(FAM_EDIT);
        break;
    case FL_DAW_NAV_FX:
        if (ui.menu) menu_close();
        open_family(FAM_FX);
        break;
    case FL_DAW_NAV_SEQ:
        if (ui.menu) menu_close();
        open_family(FAM_SEQ);
        break;
    case FL_DAW_NAV_ENV:
        if (ui.menu) menu_close();
        open_family(FAM_ENV);
        break;
    case FL_DAW_NAV_LFO:
        if (ui.menu) menu_close();
        open_family(FAM_LFO);
        break;
    case FL_DAW_NAV_ARP:
        if (ui.menu) menu_close();
        open_family(FAM_ARP);
        break;
    case FL_DAW_NAV_GLO:
        if (ui.menu) menu_close();
        open_family(FAM_GLO);
        break;
    case FL_DAW_NAV_SCL:
        if (ui.menu) menu_close();
        open_family(FAM_SCL);
        break;
    case FL_DAW_NAV_SAVE:
        if (ui.menu) menu_close();
        open_family(FAM_SAVE);
        break;
    case FL_DAW_NAV_MENU:
        if (ui.menu) {
            menu_close();
        } else {
            ui.menu = 1;
            ui.confirm = 0;
            name_close();
            song.seq_mode = 0;
        }
        break;
    case FL_DAW_NAV_BACK:
        if (ui.confirm) {
            ui.confirm = 0;
        } else if (ui.menu) {
            if (ui.menu >= 2u) ui.menu = 1u;
            else menu_close();
        } else if (ui.layer) {
            layer_let_go(0);
        } else {
            go_home();
        }
        break;
    case FL_DAW_NAV_PAGE_PREV:
        if (!ui.menu) page_turn(-1);
        break;
    case FL_DAW_NAV_PAGE_NEXT:
        if (!ui.menu) page_turn(1);
        break;
    case FL_DAW_NAV_UNDO:
        undo_swap();
        break;
    case FL_DAW_NAV_HELP:
        if (ul_help_on()) ul_help_close();
        else ul_help_open(UL_HELP_TAB_ENG);
        break;
    default:
        break;
    }
    ui.force = 1;
    ctx->fb_dirty = 1u;
    daw_unlock(ctx);
}

void fl_daw_set_mod_wheel(fl_daw_t *ctx, uint8_t val7)
{
    if (!ctx) return;
    daw_lock(ctx);
    uint8_t v = val7 & 0x7Fu;
    TSEL->mw = v;
    uint32_t ch = trk_midi_ch(song.sel % NTRK) & 15u;
    uint32_t pkt = 0x0Bu | ((0xB0u | ch) << 8) | (1u << 16) | ((uint32_t)v << 24);
    (void)midi_enqueue(pkt, 1u);
#if defined(FL_USERDSP_WASM) && FL_USERDSP_WASM
    {
        uint32_t s = song.sel % NTRK;
        if (fl_userdsp_wasm_is_loaded(s))
            fl_userdsp_wasm_push_midi(s, (uint8_t)(0xB0u | ch), 1u, v);
    }
#endif
    ui.force = 1;
    ctx->fb_dirty = 1u;
    daw_unlock(ctx);
}

void fl_daw_set_pitch_bend(fl_daw_t *ctx, uint16_t pb14)
{
    if (!ctx) return;
    daw_lock(ctx);
    if (pb14 > 16383u) pb14 = 16383u;
    ctx->pitch_bend = pb14;
    uint32_t ch = trk_midi_ch(song.sel % NTRK) & 15u;
    uint8_t lsb = (uint8_t)(pb14 & 0x7Fu);
    uint8_t msb = (uint8_t)((pb14 >> 7) & 0x7Fu);
    uint32_t pkt = 0x0Eu | ((0xE0u | ch) << 8) | ((uint32_t)lsb << 16) | ((uint32_t)msb << 24);
    (void)midi_enqueue(pkt, 1u);
#if defined(FL_USERDSP_WASM) && FL_USERDSP_WASM
    {
        uint32_t s = song.sel % NTRK;
        if (fl_userdsp_wasm_is_loaded(s))
            fl_userdsp_wasm_push_midi(s, (uint8_t)(0xE0u | ch), lsb, msb);
    }
#endif
    daw_unlock(ctx);
}

void fl_daw_set_octave(fl_daw_t *ctx, int delta)
{
    if (!ctx) return;
    daw_lock(ctx);
    if (delta == 0)
        song.octave = 0;
    else
        song.octave = (int8_t)clamp((int32_t)song.octave + (delta > 0 ? 1 : -1), -3, 3);
    ui.force = 1;
    ctx->fb_dirty = 1u;
    daw_unlock(ctx);
}

uint32_t fl_daw_shown_engine_count(void) { return NENG_SHOWN; }
uint32_t fl_daw_shown_engine_id(uint32_t shown_idx) { return eng_vis(shown_idx); }
uint32_t fl_daw_engine_rank(uint32_t eng_id) { return eng_rank(eng_id); }

const char *fl_daw_engine_name(uint32_t eng_id)
{
    uint32_t e = eng_id % NENGINES;
    return (ENGINES[e] && ENGINES[e]->name) ? ENGINES[e]->name : "?";
}

uint32_t fl_daw_family_count(void) { return UL_EFAM_N; }

const char *fl_daw_family_name(uint32_t fam_idx, int full)
{
    uint32_t f = fam_idx % UL_EFAM_N;
    return full ? UL_ENG_FAM[f].full_name : UL_ENG_FAM[f].short_name;
}

void fl_daw_family_range(uint32_t fam_idx, uint32_t *out_start, uint32_t *out_count)
{
    uint32_t f = fam_idx % UL_EFAM_N;
    if (out_start) *out_start = UL_ENG_FAM[f].start;
    if (out_count) *out_count = UL_ENG_FAM[f].count;
}

uint32_t fl_daw_preset_count(uint32_t eng_id)
{
    uint32_t e = eng_id % NENGINES;
    return ENGINES[e] ? (uint32_t)ENGINES[e]->npresets : 0u;
}

const char *fl_daw_preset_name(uint32_t eng_id, uint32_t preset_idx)
{
    uint32_t e = eng_id % NENGINES;
    if (!ENGINES[e] || !ENGINES[e]->presets || ENGINES[e]->npresets == 0u)
        return "INIT";
    return ENGINES[e]->presets[preset_idx % ENGINES[e]->npresets].name;
}

uint32_t fl_daw_mut_sect_count(void) { return UL_MUT_SECT_N; }
const char *fl_daw_mut_sect_name(uint32_t sect) { return UL_MUT_NAMES[sect % UL_MUT_SECT_N]; }

void fl_daw_get_telemetry(fl_daw_t *ctx, fl_daw_telemetry_t *out)
{
    uint32_t i, ti, voices = 0u;
    if (!ctx || !out) return;
    daw_lock(ctx);
    memset(out, 0, sizeof *out);
    ti = song.sel % NTRK;
    out->active_track = ti;
    for (i = 0; i < NTRK && i < 8u; i++) {
        if (!part_off(i))
            out->track_on_mask |= (uint8_t)(1u << i);
        if (trk[i].p[P_MUTE])
            out->track_mute_mask |= (uint8_t)(1u << i);
        for (uint32_t vi = 0; vi < NVOICE; vi++) {
            if (trk[i].v[vi].active)
                voices++;
        }
    }
    out->active_engine = trk[ti].eng_req % NENGINES;
    out->active_preset = trk[ti].preset;
    out->sound_gen = ctx->sound_gen;
    str_cpy(out->engine_name, fl_daw_engine_name(out->active_engine), sizeof out->engine_name);
    sound_name(&trk[ti], out->preset_name);
    if (ui.menu)
        str_cpy(out->page_title, "MENU", sizeof out->page_title);
    else if (ui.home)
        str_cpy(out->page_title, "HOME", sizeof out->page_title);
    else
        page_title(out->page_title);
    out->is_home = ui.home ? 1u : 0u;
    out->is_menu = ui.menu ? 1u : 0u;
    out->playing = song.playing ? 1u : 0u;
    out->recording = ((song.rec >> ti) & 1u) ? 1u : 0u;
    out->arp_latch = trk[ti].p[P_AHOLD] ? 1u : 0u;
    out->step_rec = ((step_record_mask >> ti) & 1u) ? 1u : 0u;
    out->octave = song.octave;
    out->bpm = (int16_t)clamp(song.g[G_BPM], 40, 240);
    out->master_adc = (uint16_t)daw_master_adc;
    out->mod_wheel = trk[ti].mw;
    out->pitch_bend = ctx->pitch_bend;
    out->active_voices = (uint8_t)(voices > 255u ? 255u : voices);
    out->mut_sect = ul_mut_sect % UL_MUT_SECT_N;
    out->mut_wild = ul_ext.mph_wild ? 1u : 0u;
    out->mut_undo_avail = ul_mut_undo_avail(ti) ? 1u : 0u;
    for (i = 0; i < 8u; i++)
        out->macros[i] = ul_mac_v[ti][i];
    out->rms_l = ctx->last_rms_l;
    out->rms_r = ctx->last_rms_r;
    {
        uint32_t w = ctx->ring_w;
        for (i = 0; i < 64u; i++) {
            uint32_t idx = (w - 64u + i) % DAW_RING_FRAMES;
            out->scope[i] = 0.5f * (ctx->ring_l[idx] + ctx->ring_r[idx]);
        }
    }
    for (i = 0; i < 8u; i++) {
        uint32_t kti = ti, pid = 0xFFu;
        ed_crv_v090_knob_target(i, &kti, &pid);
        if (pid < P_COUNT) {
            const param_desc_t *d = track_desc(&trk[kti], pid);
            if (d && d->label && d->label[0] != '-') {
                char vb[16];
                const char *u = NULL;
                int32_t v = trk[kti].p[pid];
                str_cpy(out->knobs[i].label, d->label, sizeof out->knobs[i].label);
                param_format(d, v, vb, &u);
                if (u && u[0]) {
                    char comb[20];
                    snprintf(comb, sizeof comb, "%s%s", vb, u);
                    str_cpy(out->knobs[i].value, comb, sizeof out->knobs[i].value);
                } else {
                    str_cpy(out->knobs[i].value, vb, sizeof out->knobs[i].value);
                }
                int32_t span = (int32_t)d->max - (int32_t)d->min;
                out->knobs[i].ratio_1000 = span > 0 ? clamp(((v - (int32_t)d->min) * 1000) / span, 0, 1000) : 0;
                continue;
            }
        }
        if (ul_ws_telem.slot[i].lbl[0]) {
            str_cpy(out->knobs[i].label, ul_ws_telem.slot[i].lbl, sizeof out->knobs[i].label);
            out->knobs[i].ratio_1000 = (int32_t)ul_ws_telem.slot[i].val7 * 1000 / 127;
            snprintf(out->knobs[i].value, sizeof out->knobs[i].value, "%d", (int)ul_ws_telem.slot[i].val7);
        } else {
            snprintf(out->knobs[i].label, sizeof out->knobs[i].label, "K%u", (unsigned)(i + 1u));
            str_cpy(out->knobs[i].value, "--", sizeof out->knobs[i].value);
            out->knobs[i].ratio_1000 = 0;
        }
    }
    /* v5.54 Live Performance Quad (via ED_CRV op 112 sub 15) + FX/True-Peak status */
    {
        uint8_t q[4] = { 112u, 15u, 0u, 64u };
        ed_n = 0u;
        if (ed_crv_handle(ED_CRV, q, 4u) && ed_n >= 11u && ed_out[0] == 112u && ed_out[1] == 15u) {
            out->perf_cut = ed_out[5];
            out->perf_res = ed_out[6];
            out->bpm_locked = ed_out[9] ? 1u : 0u;
        } else {
            out->perf_cut = 64u;
            out->perf_res = 64u;
            out->bpm_locked = (ui_prefs & PREF_BPM_LOCK) ? 1u : 0u;
        }
        out->ins_has_dispr = (trk[ti].p[P_ITYPE] == IT_DISPR ||
                              ul_ext.ins2[ti].type == IT_DISPR ||
                              ul_ins3[ti].type == IT_DISPR) ? 1u : 0u;
        out->ins_has_dyneq = (trk[ti].p[P_ITYPE] == IT_DYNEQ ||
                              ul_ext.ins2[ti].type == IT_DYNEQ ||
                              ul_ins3[ti].type == IT_DYNEQ) ? 1u : 0u;
        out->true_peak_db = ul_lufs_master.true_peak_db;
        float min_gr = 0.0f;
        for (uint32_t s = 0u; s < 3u; s++) {
            uint32_t slot = s * UL_DYNEQ_NTRK + (ti % UL_DYNEQ_NTRK);
            for (uint32_t b = 0u; b < UL_DYNEQ_BANDS; b++) {
                float g = ul_dyneq_pool[slot].gain_db[b];
                if (g < min_gr) min_gr = g;
            }
        }
        out->dyneq_gr_db = min_gr;
    }
    daw_unlock(ctx);
}

/* ---- Studio Deck 6-Tab Live Parameter Bridge ---- */
enum {
    DECK_KIND_TRK = 0,
    DECK_KIND_GLOBAL = 1,
    DECK_KIND_CRV_FILT = 2,
    DECK_KIND_MACRO = 3
};

typedef struct {
    uint8_t kind;
    uint16_t id;
} daw_deck_slot_t;

static const daw_deck_slot_t DECK_T0[12] = {
    {DECK_KIND_TRK, P_E0}, {DECK_KIND_TRK, P_E1}, {DECK_KIND_TRK, P_E2}, {DECK_KIND_TRK, P_E3},
    {DECK_KIND_TRK, P_E4}, {DECK_KIND_TRK, P_E5}, {DECK_KIND_TRK, P_E6}, {DECK_KIND_TRK, P_E7},
    {DECK_KIND_TRK, P_VOICE}, {DECK_KIND_TRK, P_DETUNE}, {DECK_KIND_TRK, P_GLIDE}, {DECK_KIND_TRK, P_SPRD}
};
static const daw_deck_slot_t DECK_T1[8] = {
    {DECK_KIND_TRK, P_FTYPE}, {DECK_KIND_CRV_FILT, 0}, {DECK_KIND_TRK, P_ED_FLT}, {DECK_KIND_TRK, P_LD_FLT},
    {DECK_KIND_TRK, P_DIST}, {DECK_KIND_TRK, P_E0}, {DECK_KIND_TRK, P_E1}, {DECK_KIND_TRK, P_E2}
};
static const daw_deck_slot_t DECK_T2[12] = {
    {DECK_KIND_TRK, P_ATK}, {DECK_KIND_TRK, P_DEC}, {DECK_KIND_TRK, P_SUS}, {DECK_KIND_TRK, P_REL},
    {DECK_KIND_TRK, P_ESYNC}, {DECK_KIND_TRK, P_LRATE}, {DECK_KIND_TRK, P_LWAVE}, {DECK_KIND_TRK, P_LPHASE},
    {DECK_KIND_TRK, P_LFADE}, {DECK_KIND_TRK, P_LD_PIT}, {DECK_KIND_TRK, P_LD_AMP}, {DECK_KIND_TRK, P_LSYNC}
};
static const daw_deck_slot_t DECK_T3[8] = {
    {DECK_KIND_MACRO, 0}, {DECK_KIND_MACRO, 1}, {DECK_KIND_MACRO, 2}, {DECK_KIND_MACRO, 3},
    {DECK_KIND_TRK, P_ATSNS}, {DECK_KIND_TRK, P_ATAMT}, {DECK_KIND_TRK, P_ED_PIT}, {DECK_KIND_TRK, P_ED_SHP}
};
static const daw_deck_slot_t DECK_T4[12] = {
    {DECK_KIND_TRK, P_DIST}, {DECK_KIND_TRK, P_CHOR}, {DECK_KIND_TRK, P_DLY}, {DECK_KIND_TRK, P_REV},
    {DECK_KIND_TRK, P_ITYPE}, {DECK_KIND_TRK, P_IMIX}, {DECK_KIND_TRK, P_SLCR}, {DECK_KIND_TRK, P_SLDEPTH},
    {DECK_KIND_GLOBAL, G_DTIME}, {DECK_KIND_GLOBAL, G_DFDBK}, {DECK_KIND_GLOBAL, G_DMIX}, {DECK_KIND_GLOBAL, G_RTYPE}
};
static const daw_deck_slot_t DECK_T5[12] = {
    {DECK_KIND_TRK, P_LEVEL}, {DECK_KIND_TRK, P_PAN}, {DECK_KIND_TRK, P_AMODE}, {DECK_KIND_TRK, P_ARATE},
    {DECK_KIND_TRK, P_AOCT}, {DECK_KIND_TRK, P_AGATE}, {DECK_KIND_TRK, P_ASWING}, {DECK_KIND_TRK, P_SLEN},
    {DECK_KIND_TRK, P_SDIV}, {DECK_KIND_TRK, P_SSWING}, {DECK_KIND_TRK, P_SGATE}, {DECK_KIND_GLOBAL, G_BPM}
};

static const daw_deck_slot_t *daw_deck_table(int tab_idx, uint32_t *out_n)
{
    switch (tab_idx) {
    case 0: *out_n = 12u; return DECK_T0;
    case 1: *out_n = 8u;  return DECK_T1;
    case 2: *out_n = 12u; return DECK_T2;
    case 3: *out_n = 8u;  return DECK_T3;
    case 4: *out_n = 12u; return DECK_T4;
    case 5: *out_n = 12u; return DECK_T5;
    default: *out_n = 0u; return NULL;
    }
}

uint32_t fl_daw_deck_param_count(int tab_idx)
{
    uint32_t n = 0u;
    (void)daw_deck_table(tab_idx, &n);
    return n;
}

int fl_daw_deck_get_param(fl_daw_t *ctx, int tab_idx, uint32_t slot_idx, fl_daw_deck_param_t *out)
{
    uint32_t n = 0u;
    const daw_deck_slot_t *tab = daw_deck_table(tab_idx, &n);
    if (!ctx || !tab || slot_idx >= n || !out)
        return 0;
    daw_lock(ctx);
    memset(out, 0, sizeof *out);
    uint32_t ti = song.sel % NTRK;
    daw_deck_slot_t sl = tab[slot_idx];
    if (sl.kind == DECK_KIND_CRV_FILT) {
        int32_t v = crv_filt[ti];
        str_cpy(out->label, "DJ TILT", sizeof out->label);
        snprintf(out->value_text, sizeof out->value_text, "%+d", (int)v);
        out->min_val = -64; out->max_val = 63; out->cur_val = v;
        out->norm = (float)(v + 64) / 127.0f;
        out->def_norm = 64.0f / 127.0f;
        out->is_bipolar = 1u;
    } else if (sl.kind == DECK_KIND_MACRO) {
        int32_t v = ul_mac_v[ti][sl.id % 8u];
        snprintf(out->label, sizeof out->label, "MAC %u", (unsigned)(sl.id + 1u));
        snprintf(out->value_text, sizeof out->value_text, "%+d%%", (int)v);
        out->min_val = -100; out->max_val = 100; out->cur_val = v;
        out->norm = (float)(v + 100) / 200.0f;
        out->def_norm = 0.5f;
        out->is_bipolar = 1u;
    } else if (sl.kind == DECK_KIND_GLOBAL) {
        const param_desc_t *d = &GP[sl.id % G_COUNT];
        int32_t v = song.g[sl.id % G_COUNT];
        char vb[16];
        const char *u = NULL;
        str_cpy(out->label, d->label, sizeof out->label);
        param_format(d, v, vb, &u);
        snprintf(out->value_text, sizeof out->value_text, "%s%s", vb, u ? u : "");
        out->min_val = d->min; out->max_val = d->max; out->cur_val = v;
        int32_t span = (int32_t)d->max - (int32_t)d->min;
        out->norm = span > 0 ? (float)(v - d->min) / (float)span : 0.0f;
        out->def_norm = span > 0 ? (float)(d->def - d->min) / (float)span : 0.0f;
        out->is_enum = (d->fmt == F_ENUM) ? 1u : 0u;
        out->is_bipolar = (d->min < 0) ? 1u : 0u;
    } else {
        const param_desc_t *d = track_desc(&trk[ti], sl.id);
        int32_t v = trk[ti].p[sl.id];
        if (d && d->label && d->label[0] != '-') {
            char vb[16];
            const char *u = NULL;
            str_cpy(out->label, d->label, sizeof out->label);
            param_format(d, v, vb, &u);
            snprintf(out->value_text, sizeof out->value_text, "%s%s", vb, u ? u : "");
            out->min_val = d->min; out->max_val = d->max; out->cur_val = v;
            int32_t span = (int32_t)d->max - (int32_t)d->min;
            out->norm = span > 0 ? (float)(v - d->min) / (float)span : 0.0f;
            out->def_norm = span > 0 ? (float)(d->def - d->min) / (float)span : 0.0f;
            out->is_enum = (d->fmt == F_ENUM) ? 1u : 0u;
            out->is_bipolar = (d->min < 0) ? 1u : 0u;
        } else {
            str_cpy(out->label, "--", sizeof out->label);
            str_cpy(out->value_text, "--", sizeof out->value_text);
        }
    }
    daw_unlock(ctx);
    return 1;
}

void fl_daw_deck_set_param(fl_daw_t *ctx, int tab_idx, uint32_t slot_idx, float norm01)
{
    uint32_t n = 0u;
    const daw_deck_slot_t *tab = daw_deck_table(tab_idx, &n);
    if (!ctx || !tab || slot_idx >= n)
        return;
    if (norm01 < 0.0f) norm01 = 0.0f;
    if (norm01 > 1.0f) norm01 = 1.0f;
    daw_lock(ctx);
    uint32_t ti = song.sel % NTRK;
    daw_deck_slot_t sl = tab[slot_idx];
    if (sl.kind == DECK_KIND_CRV_FILT) {
        crv_filt[ti] = (int8_t)clamp((int32_t)lroundf(-64.0f + norm01 * 127.0f), -64, 63);
    } else if (sl.kind == DECK_KIND_MACRO) {
        ul_mac_v[ti][sl.id % 8u] = (int8_t)clamp((int32_t)lroundf(-100.0f + norm01 * 200.0f), -100, 100);
    } else if (sl.kind == DECK_KIND_GLOBAL) {
        const param_desc_t *d = &GP[sl.id % G_COUNT];
        int32_t v = (int32_t)lroundf((float)d->min + norm01 * (float)(d->max - d->min));
        song.g[sl.id % G_COUNT] = (int16_t)clamp(v, d->min, d->max);
    } else {
        const param_desc_t *d = track_desc(&trk[ti], sl.id);
        if (d && d->max > d->min) {
            int32_t v = (int32_t)lroundf((float)d->min + norm01 * (float)(d->max - d->min));
            trk[ti].p[sl.id] = (int16_t)clamp(v, d->min, d->max);
        }
    }
    ui.force = 1;
    ctx->fb_dirty = 1u;
    daw_unlock(ctx);
}

uint32_t fl_daw_mod_slot_count(void) { return 8u; }

int fl_daw_mod_slot_get(fl_daw_t *ctx, uint32_t slot_idx, fl_daw_mod_slot_t *out)
{
    if (!ctx || slot_idx >= UL_SMAT_SLOTS || !out)
        return 0;
    daw_lock(ctx);
    memset(out, 0, sizeof *out);
    uint32_t ti = song.sel % NTRK;
    const ul_smod_slot_t *sl = &ul_smat[ti][slot_idx];
    out->src = sl->src < SM_SRC_N ? sl->src : 0u;
    out->dst = sl->dst < SM_DST_N ? sl->dst : 0u;
    out->amt = sl->amt;
    out->bypass = (sl->flags & SM_FLG_BYPASS) ? 1u : 0u;
    str_cpy(out->src_name, SM_SRC_NAMES[out->src], sizeof out->src_name);
    sm_dst_label(out->dst, out->dst_name);
    daw_unlock(ctx);
    return 1;
}

void fl_daw_mod_slot_set(fl_daw_t *ctx, uint32_t slot_idx, int src_delta, int dst_delta, int8_t amt, int toggle_bypass)
{
    if (!ctx || slot_idx >= UL_SMAT_SLOTS)
        return;
    daw_lock(ctx);
    uint32_t ti = song.sel % NTRK;
    ul_smod_slot_t *sl = &ul_smat[ti][slot_idx];
    if (src_delta != 0)
        sl->src = (uint8_t)(((int32_t)sl->src + src_delta + (int32_t)SM_SRC_N * 4) % (int32_t)SM_SRC_N);
    if (dst_delta != 0)
        sl->dst = (uint8_t)(((int32_t)sl->dst + dst_delta + (int32_t)SM_DST_N * 4) % (int32_t)SM_DST_N);
    if (amt >= -100 && amt <= 100)
        sl->amt = amt;
    if (toggle_bypass)
        sl->flags ^= SM_FLG_BYPASS;
    ul_smat_refresh_flags(ti);
    ui.force = 1;
    ctx->fb_dirty = 1u;
    daw_unlock(ctx);
}

void fl_daw_get_foa_block(const fl_daw_t *ctx, float *w, float *y, float *z, float *x, uint32_t n)
{
    uint32_t i;
    if (ctx && ctx->ambi_out_n > 0u) {
        uint32_t lim = n < ctx->ambi_out_n ? n : ctx->ambi_out_n;
        for (i = 0u; i < lim; i++) {
            if (w) w[i] = ctx->ambi_out[0][i];
            if (y) y[i] = ctx->ambi_out[1][i];
            if (z) z[i] = ctx->ambi_out[2][i];
            if (x) x[i] = ctx->ambi_out[3][i];
        }
        for (i = lim; i < n; i++) {
            if (w) w[i] = 0.0f;
            if (y) y[i] = 0.0f;
            if (z) z[i] = 0.0f;
            if (x) x[i] = 0.0f;
        }
        return;
    }
#ifdef UNLEASHED_UL_AMBI_VBAP_H
    uint32_t lim = n < UL_FOA_BUS_MAX ? n : UL_FOA_BUS_MAX;
    for (i = 0u; i < lim; i++) {
        if (w) w[i] = ul_foa_bus[0][i];
        if (y) y[i] = ul_foa_bus[1][i];
        if (z) z[i] = ul_foa_bus[2][i];
        if (x) x[i] = ul_foa_bus[3][i];
    }
    for (i = lim; i < n; i++) {
        if (w) w[i] = 0.0f;
        if (y) y[i] = 0.0f;
        if (z) z[i] = 0.0f;
        if (x) x[i] = 0.0f;
    }
#else
    for (i = 0u; i < n; i++) {
        if (w) w[i] = 0.0f;
        if (y) y[i] = 0.0f;
        if (z) z[i] = 0.0f;
        if (x) x[i] = 0.0f;
    }
#endif
}

void fl_daw_perf_quad_adjust(fl_daw_t *ctx, int knob_idx, int delta)
{
    if (!ctx || delta == 0 || knob_idx < 1 || knob_idx > 3) return;
    daw_lock(ctx);
    int32_t d_clamped = clamp(delta, -63, 63);
    uint8_t msg[4] = { 112u, 15u, (uint8_t)knob_idx, (uint8_t)(64 + d_clamped) };
    ed_n = 0u;
    (void)ed_crv_handle(ED_CRV, msg, 4u);
    daw_unlock(ctx);
}

void fl_daw_get_hoa2_block(const fl_daw_t *ctx, float *ch_out[9], uint32_t n)
{
    uint32_t ch, i;
    if (!ch_out) return;
    if (ctx && ctx->ambi_out_n > 0u) {
        uint32_t lim = n < ctx->ambi_out_n ? n : ctx->ambi_out_n;
        for (ch = 0u; ch < 9u; ch++) {
            float *dst = ch_out[ch];
            if (!dst) continue;
            for (i = 0u; i < lim; i++) dst[i] = ctx->ambi_out[ch][i];
            for (i = lim; i < n; i++) dst[i] = 0.0f;
        }
        return;
    }
    for (ch = 0u; ch < 9u; ch++) {
        float *dst = ch_out[ch];
        if (!dst) continue;
#ifdef UNLEASHED_UL_AMBI_VBAP_H
        uint32_t lim = n < UL_FOA_BUS_MAX ? n : UL_FOA_BUS_MAX;
        for (i = 0u; i < lim; i++) dst[i] = ul_hoa2_bus[ch][i];
        for (i = lim; i < n; i++) dst[i] = 0.0f;
#else
        for (i = 0u; i < n; i++) dst[i] = 0.0f;
#endif
    }
}

int fl_daw_mts_esp_has_master(const fl_daw_t *ctx)
{
    if (!ctx || !ctx->mts_client) return 0;
    return MTS_HasMaster(ctx->mts_client) ? 1 : 0;
}

void fl_daw_mts_esp_set_test_override(int active, uint8_t note, int32_t c10)
{
    if (active) {
        ul_mts_esp_set_note(note, c10);
        ul_mts_esp_set_active(1);
    } else {
        ul_mts_esp_clear();
    }
}

int32_t fl_daw_mts_esp_get_note_c10(uint8_t note)
{
    return ul_mts_esp_active ? ul_mts_esp_retune_c10[note & 127u] : 0;
}
