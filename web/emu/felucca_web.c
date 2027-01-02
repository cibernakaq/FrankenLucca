/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments
 * The design (the device clock driven by the audio the worklet asks for, the exports below, the saved
 * flash handed back before boot) follows X0X's browser build, web/emu/x0x_web.c of charlesvestal/fm1-x0x
 * (GPL-3.0), a Felucca fork. */
/* Felucca in the browser: the firmware's sources, as the host tests build them (tests/hostsim.c: libc,
 * engines, voices, FX, sequencer; then the UI, main.c, storage and projects, in src/felucca.c's order),
 * compiled to WebAssembly and run in an AudioWorklet against a simulated FM-1:
 *   - the device clock: TIMER4 ticks (24 MHz) and fm1_ms advance with the audio the worklet asks for; the
 *     audio ISR (audio.c fm1_alnk0_irq, the real one) renders each I2S half (HALF_FRAMES) as the DMA would
 *     ask for it, and the main loop (main.c's, below in web_frame) runs every 15 ms, with ui_input on every
 *     millisecond in between as main.c's wait loop calls it;
 *   - the panel: buttons and encoders by their printed labels (panel.c's table maps them to the matrix),
 *     the keys as fm1_in.notes, the LEDs read back from fm1_led / fm1_led_dim through the key matrix;
 *   - the screen: lcd_fill / lcd_blit into an 800 x 600 RGB565 frame (native Unleashed resolution);
 *   - the flash: a 1 MiB NOR image behind storage.c's hooks (settings, projects, user presets, the user
 *     sample slots read through it as XIP); the page keeps its storage sectors and gives them back at boot.
 * Not here: USB (MIDI, audio, the editor, updates), TRS MIDI, the serial console, the battery (full), the
 * crash / UBOOT paths. Nothing of the firmware changes for this file.
 *   web/emu/build.sh  ->  build/emu/{felucca.wasm, worklet.js, index.html} */
#include <stdint.h>

#define FELUCCA_WEB 1
#ifndef FELUCCA_UNLEASHED
#define FELUCCA_UNLEASHED 1
#endif
#ifndef FELUCCA_CDC
#define FELUCCA_CDC 1                    /* as src/felucca.c: MENU > USB SERIAL is there (nothing behind it) */
#endif
#define FELUCCA_FLASH 1
#define FELUCCA_OTA 0
#define FELUCCA_UAC 0
#define FELUCCA_UART 0
#ifndef FELUCCA_VERSION
#define FELUCCA_VERSION "WEB"
#endif

static uint8_t nor[0x100000];            /* the SPI NOR (erased: 0xFF) */
#define SMP_USER_XIP(k) ((const uint8_t *)nor + SMP_USER_BASE + (k) * SMP_USER_SIZE)   /* eng_sample.c */
#define main hostsim_main
#include "../../tests/hostsim.c"
#undef main

/* ------------------------------------------------------------ the clock --- */
#define FM1_TICKS_PER_US 24u             /* TIMER4: 24 MHz */
static uint32_t web_ticks;
static uint32_t fm1_ticks(void) { return web_ticks; }

/* ------------------------------------------------------ audio (ALNK0) --- */
static uint32_t web_half;                /* the half the next render fills */
#define FM1_AUDIO_HALF 1u
static uint8_t fm1_audio_pending(void) { return FM1_AUDIO_HALF; }
static void fm1_audio_ack_aux(uint8_t p) { (void)p; }
static uint32_t fm1_audio_free_half(void) { return web_half; }
static void fm1_audio_ack_half(void) {}
static void fm1_audio_init(int32_t *buf, uint32_t words, void (*isr)(void), uint32_t prio)
{ (void)buf; (void)words; (void)isr; (void)prio; }
static void fm1_audio_stop(void) {}
void isr_alnk0(void) {}
#include "../../firmware/src/audio.c"
#if FELUCCA_UNLEASHED
#include "../../firmware/src/unleashed/mi/mi_fx.h"
#include "../../firmware/src/unleashed/mi/mi_synth.h"
#endif

/* ------------------------------------------------------------ the panel --- */
#define FM1_NCOL 11u
static const int8_t FM1_KEYMAP[6][FM1_NCOL] = {      /* as bsp/boards/fm1/fm1_input.h: key id at (column, row bit) */
    {-1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1},
    { 5, 11,  4, 10,  3,  9,  2,  8, -1, -1, -1},
    {34, 35, 36, 37, 38, 40, 39, 13,  7,  6, 12},
    {23, 24, 25, 26, 27, 28, 29, 30, 31, 32, 33},
    { 0,  1, 15, 14, 17, 16, 19, 18, 20, 21, 22},
    {-1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1},
};
static uint8_t fm1_led[FM1_NCOL], fm1_led_dim[FM1_NCOL], fm1_led_breath[FM1_NCOL], fm1_led_mid[FM1_NCOL];
static uint32_t web_dim_lo;
static void fm1_led_dim_level(uint32_t lo) { web_dim_lo = lo; }
/* the power-on LED sweep (bsp/boards/fm1/fm1_input.h fm1_led_anim_start, the picture bsp/boards/fm1/fm1_led_anim.h): its frame from the
 * clock (a scan frame 1.1 ms), the page draws each LED's level (web_anim_levels); at its end, or on a key or a button
 * down, the last picture (the glow everywhere, or dark) and the UI's LEDs from the next frame, as the scan does */
#include "../../firmware/bsp/boards/fm1/fm1_led_anim.h"
static uint32_t web_anim_t0, web_anim_glow, web_anim_run, web_anim_idle;   /* (idle: 1.2's idle animation, MENU >
                                                                              * ANIM IDLE: fm1_idle_level, endless) */
static uint32_t web_anim_frame(void) { return (web_ticks - web_anim_t0) / (1100u * FM1_TICKS_PER_US); }
static void fm1_led_anim_start(uint32_t glow)
{
    web_anim_idle = 0;
    memset(fm1_led, 0, sizeof fm1_led);
    memset(fm1_led_dim, 0, sizeof fm1_led_dim);
    memset(fm1_led_breath, 0, sizeof fm1_led_breath);
    memset(fm1_led_mid, 0, sizeof fm1_led_mid);
    web_anim_t0 = web_ticks;
    web_anim_glow = glow != 0u;
    web_anim_run = 1;
}
static int fm1_led_anim_on(void)
{
    if (web_anim_run && web_anim_idle && (fm1_in.notes || fm1_in.buttons))
        web_anim_run = 0;                       /* (the idle animation: ended, the UI's LEDs from now) */
    if (web_anim_run && !web_anim_idle && (web_anim_frame() >= FM1_ANIM_FRAMES || fm1_in.notes || fm1_in.buttons)) {
        uint32_t c, r;
        web_anim_run = 0;
        for (c = 0; c < FM1_NCOL; c++)
            for (r = 1; r < 5u; r++)
                if (web_anim_glow && FM1_KEYMAP[r][c] >= 0)
                    fm1_led_dim[c] |= (uint8_t)(1u << r);
    }
    return (int)web_anim_run;
}
static void fm1_led_idle_start(uint32_t glow)
{
    fm1_led_anim_start(glow);
    web_anim_idle = 1;
}
static int fm1_led_idle_on(void) { return fm1_led_anim_on() && web_anim_idle; }
static void fm1_led_anim_stop(void) { web_anim_run = 0; }
static uint32_t web_pressed, web_released, web_notes_pressed;
static int32_t web_enc_steps[7];
static uint32_t fm1_input_edges(uint32_t *released)
{
    uint32_t p = web_pressed;
    if (released)
        *released = web_released;
    web_pressed = web_released = 0;
    return p;
}
static uint32_t fm1_input_note_edges(void) { uint32_t n = web_notes_pressed; web_notes_pressed = 0; return n; }
static int32_t fm1_enc_take(uint32_t e) { int32_t s = web_enc_steps[e % 7u]; web_enc_steps[e % 7u] = 0; return s; }
static void fm1_input_init(void) {}
static void fm1_input_tick(void) {}
static void fm1_wdt_feed(void) {}
static void fm1_irq_off(void) {}
static void fm1_irq_on(void) {}

/* ----------------------------------------------------------- the screen --- */
#if FELUCCA_UNLEASHED
#ifndef FM1CORE_RFM1
#define FM1CORE_RFM1 1
#endif
static uint32_t web_fb_w = 800u, web_fb_h = 600u;
static uint16_t web_fb[800u * 600u];     /* RGB565 BE framebuffer (native 800x600) */
#else
static const uint32_t web_fb_w = 240u, web_fb_h = 240u;
static uint16_t web_fb[240 * 240];       /* RGB565 as the panel gets it (high byte first) */
#endif
static uint32_t web_draws;
static void lcd_fill(uint32_t x, uint32_t y, uint32_t w, uint32_t h, uint16_t c)
{
    uint32_t i, j;
    uint16_t sw = (uint16_t)((c >> 8) | (c << 8));
    for (j = 0; j < h && y + j < web_fb_h; j++)
        for (i = 0; i < w && x + i < web_fb_w; i++)
            web_fb[(y + j) * web_fb_w + x + i] = sw;
    web_draws++;
}
static void lcd_blit(uint32_t x, uint32_t y, uint32_t w, uint32_t h, const uint16_t *p)
{
    uint32_t i, j;
    for (j = 0; j < h && y + j < web_fb_h; j++)
        for (i = 0; i < w && x + i < web_fb_w; i++)
            web_fb[(y + j) * web_fb_w + x + i] = p[j * w + i];
    web_draws++;
}
static void lcd_sync(void) {}
static void lcd_power(uint32_t s)              /* MENU > SCREEN OFF (lcd.c): off, the page dark; on: redrawn before */
{
    if (!s) {
        memset(web_fb, 0, (size_t)web_fb_w * web_fb_h * sizeof web_fb[0]);
        web_draws++;
    }
}
static void lcd_wake_now(void) {}
static void lcd_init(void) {}

#include "../../firmware/src/gfx.c"
#include "../../firmware/src/panel.c"
#include "../../firmware/src/ui.c"
#include "../../firmware/src/menu_items.c"
#include "../../firmware/src/icons.c"
#include "../../firmware/src/ui_graph.c"
#include "../../firmware/src/ui_draw.c"
#include "../../firmware/src/ui_menu.c"
#include "../../firmware/src/ui_input.c"
#include "../../firmware/src/ui_layer.c"
#if FELUCCA_UNLEASHED
_Static_assert(UL_NATIVE_W == 800u && UL_NATIVE_H == 600u, "Web demo requires native 800x600");
#endif

/* ------------------------------------------------------------ the flash --- */
static uint32_t web_flash_writes;
static uint8_t flash_ok;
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
    web_flash_writes++;
    return 0;
}
static int st_prog(uint32_t off, const void *src, uint32_t n)       /* NOR: a write only clears bits */
{
    const uint8_t *s = src;
    uint32_t i;
    if (off >= sizeof nor || n > sizeof nor - off)
        return -8;
    for (i = 0; i < n; i++)
        nor[off + i] &= s[i];
    web_flash_writes++;
    return 0;
}
static uint32_t irq_save(void) { return 0; }
static void irq_restore(uint32_t f) { (void)f; }
static uint32_t fl_jedec_ram(void) { return 0x856014u; }             /* the FM-1's part (project.c) */
static void fl_plain_window_init(void) {}
#define FL_FAR(fn) (fn)
#include "../../firmware/src/storage.c"
#include "../../firmware/src/upreset.c"
#include "../../firmware/src/project.c"
#if FELUCCA_UNLEASHED
/* Standalone Wasm demo has no rfm1_host_1 fs1 host syscalls: compile fs1_ul.c with its safe in-memory stubs */
#ifdef FM1CORE_RFM1
#undef FM1CORE_RFM1
#define WEB_RESTORE_RFM1 1
#endif
#include "../../firmware/src/unleashed/fs1_ul.c"
#ifdef WEB_RESTORE_RFM1
#define FM1CORE_RFM1 1
#undef WEB_RESTORE_RFM1
#endif
#include "../../firmware/src/unleashed/p600/p600_store.c"
#endif

/* ------------------------------------------------- main.c and its HAL --- */
#if FELUCCA_CPU2
typedef struct { uint32_t magic, count, vec, pc, emu, dbg, rets, core; } fm1_crash_t;
#else
typedef struct { uint32_t magic, count, vec, pc, emu, dbg, rets; } fm1_crash_t;
#endif
#define FM1_CRASH_MAGIC 0x43525348u
static fm1_crash_t fm1_crash;                     /* (none: main.c boot_leds runs the sweep) */
static struct { uint8_t p3_rst, wdt_con; uint32_t rst_src; } fm1_boot;
uint32_t _data_start[1], _data_end[1], _data_load[1], _bss_start[1], _bss_end[1];
uint32_t _pool_start[1], _pool_end[1], _rt_start[1], _rt_end[1], _rt_load[1];
static uint32_t web_master_adc = 700;   /* MASTER, 0..1023 as the ADC reads it */
enum { FM1_ADC_BATT = 3, FM1_ADC_MASTER = 4 };
static int32_t fm1_adc_read(uint32_t ch) { return ch == FM1_ADC_MASTER ? (int32_t)web_master_adc : 620; }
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
/* the second core (felucca-bsp chip/fm1_cpu1.h): none here, legacy FM-1 PI32V2 only */
static uint8_t fm1_cpu1_on, fm1_cpu1_gave_up;
static void fm1_cpu1_stop(void) {}
static int fm1_cpu1_start(void) { return -1; }
#endif
#if FELUCCA_CDC
static void cdc_task(void) {}
#endif
/* main.c's calls into the USB driver (registers): nothing here (usb.c's own functions stay as they are) */
#define usb_poll() ((void)0)
#define usb_start() ((void)0)
#define usb_retry(ms) ((void)(ms))
#define usb_detach() ((void)0)
#include "../../firmware/src/master.c"
#include "../../firmware/src/main.c"
#undef usb_poll
#undef usb_start
#undef usb_retry
#undef usb_detach

/* --------------------------------------------------------- the device --- */
static uint32_t web_booted, web_boot_ms, web_last_frame;

/* main.c fm1_main's boot, up to the main loop (no USB, no UART, no panel setup) */
static void web_power_on(void)
{
    persist_boot();
    settings_init();
#if FELUCCA_UNLEASHED
    if (persist_saved.magic != PERSIST_MAGIC) {
        settings.magic = SETTINGS_MAGIC;
        settings.palette = UI_DEFAULT_INDEX; /* FREAK charcoal-obsidian studio default */
        palette_apply();
    }
    p600_boot();
    ul_lay.host_w = UL_NATIVE_W;
    ul_lay.host_h = UL_NATIVE_H;
    web_fb_w = UL_NATIVE_W;
    web_fb_h = UL_NATIVE_H;
    ul_lay_sync();
#endif
    usb_serial_apply();
    lcd_init();
    draw_splash();                        /* main.c: the splash (ui_draw.c) */
    memset(&felucca_dbg, 0, sizeof felucca_dbg);
    felucca_dbg.magic = DBG_MAGIC;
    fm1_input_init();
    fm1_adc_init();
    panel_init();
    felucca_init();
    master_boot();                        /* main.c (#137): the pot's level from the first block */
    kb_boot_hold = 1;                     /* main.c (#137): the keys silent under the splash */
    audio_init();
#if FELUCCA_UNLEASHED
    mi_w3_bind_fx(&ul_w3_hooks);
    mi_w3_bind_synth(&ul_w3_hooks);
    mi_v220_bind_neural(&ul_v220_neural_hooks);
    ul_lufs_init(&ul_lufs_master, FS);
#endif
    boot_leds();                          /* main.c: the power-on LED sweep, from the scan's start */
    autosave_boot(boot_clean);            /* main.c: the last session's music (1.2, project.c) */
#if FELUCCA_UNLEASHED
    fs1_boot();                           /* probe/init rfm1_host_1 /data/ directories (non-blocking) */
#endif
    web_boot_ms = fm1_ms + 430u;         /* main.c: 30 + 400 ms before the first frame */
    web_booted = 1;
}

/* one pass of main.c fm1_main's loop (what the browser has: no USB, editor, UBOOT, console) */
static void web_frame(void)
{
    int32_t b = fm1_adc_read(FM1_ADC_BATT);
    if (b > 0)
        song.batt_raw = song.batt_raw ? song.batt_raw + (b - song.batt_raw) / 32 : b;
    master_poll();
    felucca_dbg.ui_frames++;
    ui_input();
    settings_poll();
    autosave_poll();
#if FELUCCA_UNLEASHED
    p600_store_poll();
#endif
    ui_leds();
    ui_draw();
}

/* output ring, stereo float, filled by web_ms, drained by web_render */
#define RING 4096u
static float ring[RING * 2];
static uint32_t ring_w, ring_r, web_samples_due;
static uint32_t web_host_fs = FS;
static double web_resamp_phase;

/* one millisecond of the device: the clock, the audio halves due by now, optionally the 15 ms UI frame */
static void web_ms_step(int allow_ui_draw)
{
    fm1_ms++;
    web_ticks += 1000u * FM1_TICKS_PER_US;
    web_samples_due += FS;
    while (web_samples_due >= 1000u * HALF_FRAMES) {      /* an I2S half: the audio ISR renders it */
        uint32_t k;
        const int32_t *o = &abuf[web_half * HALF_WORDS];
        web_samples_due -= 1000u * HALF_FRAMES;
        fm1_alnk0_irq();
#if FELUCCA_UNLEASHED
        if (ul_f32_out_valid && abuf_f32_valid[web_half]) {
            const float *fl_p = abuf_f32_l[web_half];
            const float *fr_p = abuf_f32_r[web_half];
            for (k = 0; k < HALF_FRAMES; k++) {
                uint32_t i = (ring_w++ % RING) * 2u;
                ring[i] = fl_p[k] * 0.5f;
                ring[i + 1u] = fr_p[k] * 0.5f;
            }
        } else
#endif
        {
            for (k = 0; k < HALF_FRAMES; k++) {
                uint32_t i = (ring_w++ % RING) * 2u;
                ring[i] = (float)o[2u * k] / 8388608.0f;
                ring[i + 1] = (float)o[2u * k + 1u] / 8388608.0f;
            }
        }
        web_half ^= 1u;
    }
    if (!web_booted || (int32_t)(fm1_ms - web_boot_ms) < 0) {
#if FELUCCA_UNLEASHED
        if (web_booted && (fm1_ms & 7u) == 0u)
            fs1_poll_tick();
#endif
        return;
    }
    if (web_boot_ms) {                                    /* main.c: the splash goes, the loop starts */
        web_boot_ms = 0;
        kb_boot_hold = 0;
        lcd_fill(0, 0, web_fb_w, web_fb_h, T_BG);
        web_last_frame = fm1_ms - 15u;
    }
    if (allow_ui_draw && fm1_ms - web_last_frame >= 15u) { /* main.c: a frame, then ui_input until 15 ms are over */
        web_last_frame = fm1_ms;
#if FELUCCA_UNLEASHED
        fs1_poll_tick();
#endif
        web_frame();
    } else {
#if FELUCCA_UNLEASHED
        if (!allow_ui_draw && (fm1_ms & 7u) == 0u)
            fs1_poll_tick();
#endif
        ui_input();                                       /* main.c's wait loop */
    }
}

static void web_ms(void)
{
    web_ms_step(1);
}

#define EXPORT __attribute__((used, visibility("default")))
#undef __attribute__

static float out_l[1024], out_r[1024];
EXPORT float *web_out_l(void) { return out_l; }
EXPORT float *web_out_r(void) { return out_r; }

static inline float web_lagrange4(float ym1, float y0, float y1, float y2, float t)
{
    float tm1 = t - 1.0f;
    float tp1 = t + 1.0f;
    float tm2 = t - 2.0f;
    float w_m1 = (-t * tm1 * tm2) * (1.0f / 6.0f);
    float w_0  = (tp1 * tm1 * tm2) * 0.5f;
    float w_1  = (-tp1 * t * tm2) * 0.5f;
    float w_2  = (tp1 * t * tm1) * (1.0f / 6.0f);
    return w_m1 * ym1 + w_0 * y0 + w_1 * y1 + w_2 * y2;
}

static void web_render_core(uint32_t n, int allow_ui_draw)
{
    uint32_t k;
    if (n > 1024u)
        n = 1024u;
    if (web_host_fs == FS) {
        while (ring_w - ring_r < n)
            web_ms_step(allow_ui_draw);
        for (k = 0; k < n; k++) {
            uint32_t i = (ring_r++ % RING) * 2u;
            out_l[k] = ring[i];
            out_r[k] = ring[i + 1u];
        }
        return;
    }
    {
        const double step = (double)FS / (double)web_host_fs;
        for (k = 0; k < n; k++) {
            while (ring_w - ring_r < 3u)
                web_ms_step(allow_ui_draw);
            {
                uint32_t i_m1 = ((ring_r - 1u) % RING) * 2u;
                uint32_t i_0  = (ring_r % RING) * 2u;
                uint32_t i_1  = ((ring_r + 1u) % RING) * 2u;
                uint32_t i_2  = ((ring_r + 2u) % RING) * 2u;
                float t = (float)web_resamp_phase;
                out_l[k] = web_lagrange4(ring[i_m1],      ring[i_0],      ring[i_1],      ring[i_2],      t);
                out_r[k] = web_lagrange4(ring[i_m1 + 1u], ring[i_0 + 1u], ring[i_1 + 1u], ring[i_2 + 1u], t);
            }
            web_resamp_phase += step;
            if (web_resamp_phase >= 1.0) {
                uint32_t adv = (uint32_t)web_resamp_phase;
                web_resamp_phase -= (double)adv;
                ring_r += adv;
            }
        }
    }
}

/* n frames (<= 1024) into out_l / out_r: the device runs until they exist */
EXPORT void web_render(uint32_t n)
{
    web_render_core(n, 1);
}

/* decoupled audio-only render (skips heavy web_frame/ui_draw inside the AudioWorklet quantum) */
EXPORT void web_render_audio(uint32_t n)
{
    web_render_core(n, 0);
}

/* throttled UI / persistence step called from AudioWorklet publish() (~30 Hz) */
EXPORT void web_ui_step(void)
{
    if (!web_booted || web_boot_ms)
        return;
    if (fm1_ms - web_last_frame >= 15u) {
        web_last_frame = fm1_ms;
#if FELUCCA_UNLEASHED
        fs1_poll_tick();
#endif
        web_frame();
    }
}

EXPORT void web_set_sample_rate(uint32_t hz)
{
    if (hz < 22050u)
        hz = 22050u;
    if (hz > 192000u)
        hz = 192000u;
    if (web_host_fs != hz) {
        web_host_fs = hz;
        web_resamp_phase = 0.0;
    }
}

static float web_ain_scratch[1024];
static double web_ain_phase;
EXPORT float *web_ain_buf(void) { return web_ain_scratch; }
EXPORT uint32_t web_ain_buf_cap(void) { return 1024u; }
EXPORT uint32_t web_ain_written(void)
{
#if FELUCCA_UNLEASHED
    return ul_ain_w;
#else
    return 0u;
#endif
}
EXPORT void web_ain_push(uint32_t n)
{
#if FELUCCA_UNLEASHED
    uint32_t i;
    if (!n)
        return;
    if (n > 1024u)
        n = 1024u;
    ul_voc_ext_active_frames = 22050u;
    if (web_host_fs == FS) {
        for (i = 0u; i < n; i++) {
            float fv = web_ain_scratch[i];
            int32_t s;
            if (!(fv >= -1.0f && fv <= 1.0f))
                fv = fv > 1.0f ? 1.0f : (fv < -1.0f ? -1.0f : 0.0f);
            s = (int32_t)(fv * 32767.0f);
            if (s > 32767) s = 32767;
            if (s < -32767) s = -32767;
            ul_ain_ring[ul_ain_w & (UL_AIN_LEN - 1u)] = (int16_t)s;
            ul_ain_ring_f32[ul_ain_w & (UL_AIN_LEN - 1u)] = fv;
            ul_ain_w++;
        }
        return;
    }
    {
        const double step = (double)web_host_fs / (double)FS;
        while (web_ain_phase < (double)n) {
            uint32_t idx0 = (uint32_t)web_ain_phase;
            uint32_t idx1 = idx0 + 1u < n ? idx0 + 1u : idx0;
            float frac = (float)(web_ain_phase - (double)idx0);
            float f0 = web_ain_scratch[idx0];
            float f1 = web_ain_scratch[idx1];
            float fv = f0 + (f1 - f0) * frac;
            int32_t s;
            if (!(fv >= -1.0f && fv <= 1.0f))
                fv = fv > 1.0f ? 1.0f : (fv < -1.0f ? -1.0f : 0.0f);
            s = (int32_t)(fv * 32767.0f);
            if (s > 32767) s = 32767;
            if (s < -32767) s = -32767;
            ul_ain_ring[ul_ain_w & (UL_AIN_LEN - 1u)] = (int16_t)s;
            ul_ain_ring_f32[ul_ain_w & (UL_AIN_LEN - 1u)] = fv;
            ul_ain_w++;
            web_ain_phase += step;
        }
        web_ain_phase -= (double)n;
    }
#else
    (void)n;
#endif
}

/* the flash: erased, then the page's saved sectors (web_nor), then boot */
EXPORT uint8_t *web_nor(void) { return nor; }
EXPORT uint32_t web_nor_size(void) { return sizeof nor; }
EXPORT void web_nor_erase(void) { memset(nor, 0xFF, sizeof nor); }
EXPORT uint32_t web_flash_writes_count(void) { return web_flash_writes; }
EXPORT void web_boot(void)
{
    if (!web_booted)
        web_power_on();
}

/* input, by the printed labels: buttons bit b = B_FX .. B_OCTUP (panel.c), keys bit k = key k (F3 .. G5),
 * encoders by role (EN_SELECT .. EN_K4), MASTER 0..1023 */
static uint32_t web_btn_labels, web_key_mask;
EXPORT void web_buttons(uint32_t labels)
{
    uint32_t m = 0, b, old = fm1_in.buttons;
    web_btn_labels = labels;
    for (b = 0; b < NB; b++)
        if ((labels >> b) & 1u)
            m |= 1u << panel.btn[b];
    web_pressed |= m & ~old;
    web_released |= old & ~m;
    fm1_in.buttons = m;
}
EXPORT void web_keys(uint32_t mask)
{
    uint32_t old = fm1_in.notes;
    mask &= (1u << 27) - 1u;
    web_key_mask = mask;
    web_notes_pressed |= mask & ~old;
    fm1_in.notes = mask;
}
EXPORT void web_enc(uint32_t role, int32_t n)
{
    if (role < NE)
        web_enc_steps[panel.enc[role] % 7u] += n * panel.dir[role];
}
EXPORT void web_master(uint32_t v) { web_master_adc = v > 1023u ? 1023u : v; }
/* a channel message from Web MIDI, as a USB-MIDI packet arrives (usb.c midi_enqueue): 0 = the ring was full */
EXPORT uint32_t web_midi(uint32_t status, uint32_t d1, uint32_t d2)
{
    if (status < 0x80u || status >= 0xF0u)
        return 1;
    return (uint32_t)midi_enqueue((status >> 4) | status << 8 | (d1 & 127u) << 16 | (d2 & 127u) << 24, 1);
}

/* the LEDs: bit b = the button labelled b lit (bit 14: PLAY's green), keys bit k; the dim glow and the breath alike */
static uint32_t led_on(const uint8_t *l, uint32_t id)
{
    uint32_t c, r;
    for (c = 0; c < FM1_NCOL; c++)
        for (r = 1; r < 5u; r++)
            if (FM1_KEYMAP[r][c] == (int8_t)id)
                return (l[c] >> r) & 1u;
    return 0;
}
static uint32_t led_buttons(const uint8_t *l)
{
    uint32_t b, m = 0;
    for (b = 0; b < NB; b++)
        m |= led_on(l, panel.btn[b]) << b;
    return m;
}
static uint32_t led_keys(const uint8_t *l)
{
    uint32_t k, m = 0;
    for (k = 0; k < 27u; k++)
        m |= led_on(l, 14u + k) << k;
    return m;
}
EXPORT uint32_t web_lit_buttons(void)
{
    return led_buttons(fm1_led) | ((fm1_led[LED_PLAY_GREEN >> 3] >> (LED_PLAY_GREEN & 7u)) & 1u) << 14;
}
EXPORT uint32_t web_lit_keys(void) { return led_keys(fm1_led); }
EXPORT uint32_t web_dim_buttons(void) { return led_buttons(fm1_led_dim); }
EXPORT uint32_t web_dim_keys(void) { return led_keys(fm1_led_dim); }
EXPORT uint32_t web_dim_level(void) { return web_dim_lo; }
EXPORT uint32_t web_breath_buttons(void) { return led_buttons(fm1_led_breath); }   /* #119: dark .. ~60 % of lit */
EXPORT uint32_t web_breath_keys(void) { return led_keys(fm1_led_breath); }
EXPORT uint32_t web_mid_keys(void) { return led_keys(fm1_led_mid); }   /* the DRUM grid's beats: a steady mid level */
/* the power-on sweep (or 1.2's idle animation) running: each LED's level now (bsp/boards/fm1/fm1_led_anim.h: 0..64 /64 of lit, | 0x80 the glow under
 * it), 0..13 the buttons by label, 14..40 the keys F3..G5; 0 when it is not */
EXPORT uint8_t *web_anim_levels(void)
{
    static uint8_t lv[FM1_ANIM_NBTN + FM1_ANIM_NKEY];
    uint32_t f = web_anim_frame(), i;
    if (!fm1_led_anim_on())
        return 0;
    for (i = 0; i < FM1_ANIM_NBTN + FM1_ANIM_NKEY; i++)
        lv[i] = (uint8_t)(web_anim_idle ? fm1_idle_level : fm1_anim_level)(f, i < FM1_ANIM_NBTN ? (i < NB ? panel.btn[i] : i) : i,
                                                                          web_anim_glow);
    return lv;
}

/* for the test and the bench (web/emu/emu_test.mjs), a heavy song straight into the tracks (as hostsim's
 * renders set them): T1 FM6 PAD, T2 PHYS DRONE STRING (SYMP), T3 GRAIN CLOUD PAD, 4-note chords on all 16
 * steps, held; T4 DRUM, kick snare and hats. PLAY is the page's (or the test's) to press */
EXPORT void web_test_heavy(void)
{
    static const uint8_t ENG[3][2] = {{12, 4}, {ENGI_PHYS, 7}, {8, 0}};
    static const uint8_t CH[4][4] = {{48, 55, 60, 64}, {45, 52, 57, 60}, {41, 48, 53, 57}, {43, 50, 55, 59}};
    uint32_t p, i;
    for (p = 0; p < 3u; p++) {
        track_t *t = &trk[p];
        host_preset(t, ENG[p][0], ENG[p][1]);
        t->p[P_VOICE] = V_POLY;
        t->p[P_SUS] = 127;
        for (i = 0; i < 16u; i++) {
            uint8_t n[4], k;
            for (k = 0; k < 4u; k++)
                n[k] = (uint8_t)(CH[i / 4u][k] + 12u * p);
            put_step(t, i, 4, n, ST_NOTE, 0);
        }
    }
    host_drums(&trk[3]);
    for (i = 0; i < 16u; i++) {
        uint8_t n[4];
        uint32_t k = 0;
        if (i % 4u == 0u)
            n[k++] = 36;
        if (i == 4u || i == 12u)
            n[k++] = 38;
        n[k++] = i % 2u ? 42 : 46;
        put_step(&trk[3], i, k, n, ST_NOTE, 0);
    }
    ui.force = 1;
}

EXPORT uint32_t web_test_user_preset(uint32_t i) { return (uint32_t)up_used(i); }

EXPORT uint32_t web_test_step_record_mask(void) { return step_record_mask; }
EXPORT uint32_t web_test_cursor(void) { return ui.cursor; }
EXPORT uint32_t web_test_step_note(uint32_t i, uint32_t k) { return i < NSTEP && k < TSEL->step[i].n ? TSEL->step[i].note[k] : 255u; }
EXPORT uint32_t web_test_step_count(uint32_t i) { return i < NSTEP ? TSEL->step[i].n : 0; }
EXPORT uint32_t web_test_seq_idx(void) { return TSEL->seq_idx; }

#if FELUCCA_UNLEASHED
static uint8_t web_touch_active;
EXPORT void web_touch(uint32_t x, uint32_t y, uint32_t down)
{
    int32_t kind;
    int32_t cx = (int32_t)(x < web_fb_w ? x : (web_fb_w ? web_fb_w - 1u : 0u));
    int32_t cy = (int32_t)(y < web_fb_h ? y : (web_fb_h ? web_fb_h - 1u : 0u));
    if (down == 3u) {
        kind = UL_TOUCH_CANCEL;
        web_touch_active = 0u;
    } else if (down) {
        kind = web_touch_active ? UL_TOUCH_MOVE : UL_TOUCH_DOWN;
        web_touch_active = 1u;
    } else {
        if (!web_touch_active)
            return;
        kind = UL_TOUCH_UP;
        web_touch_active = 0u;
    }
    if (ul_touch_event(kind, cx, cy, 0))
        ui.force = 1;
}
#else
EXPORT void web_touch(uint32_t x, uint32_t y, uint32_t down)
{
    (void)x; (void)y; (void)down;
}
#endif

EXPORT void web_select_engine(uint32_t eng, uint32_t preset)
{
    uint32_t e = eng % NENGINES;
    if (!eng_ok(e))
        return;
    select_engine(e);
    if (preset > 0u) {
        const engine_t *en = ENGINES[e];
        if (en->npresets) {
            apply_preset(preset % en->npresets);
#if FELUCCA_UNLEASHED
            ul_preset_base_capture(TSEL);
#endif
        }
    }
    ui.force = 1;
}

EXPORT uint32_t web_engine(void) { return TSEL->eng_req; }

EXPORT uint16_t *web_screen(void) { return web_fb; }
EXPORT uint32_t web_screen_w(void) { return web_fb_w; }
EXPORT uint32_t web_screen_h(void) { return web_fb_h; }
EXPORT uint32_t web_screen_draws(void) { return web_draws; }
EXPORT uint32_t web_now_ms(void) { return fm1_ms; }
EXPORT uint32_t web_playing(void) { return song.playing; }
EXPORT uint32_t web_sample_rate(void) { return web_host_fs; }

#if FELUCCA_UNLEASHED
/* ---------------------------------------- Unleashed Workstation WS bridge --- */
typedef struct {
    int16_t p[P_COUNT];
    uint8_t eng_req, preset, user, trk_init;
    uint8_t has_a, showing_a;
    ul_duell_trk_t duell;
    ul_ins2_cfg_t ins2;
    ul_p6_cfg_t p6;
    ul_fumi_trk_t fumi;
    ul_skiff_trk_t sk;
    int8_t crv_filt;
    lfo2_cfg_t lfo2;
    uint8_t fm6[FP_SIZE];
    uint8_t fm6_slot;
#ifdef UNLEASHED_UL_HYPER8_STATE_H
    ul_h8_trk_t h8;
#endif
#ifdef UNLEASHED_VAPRO_DSP_DONE
    ul_vapro_cfg_t vapro;
#endif
} web_cmp_slot_t;

static web_cmp_slot_t web_cmp_buf[NTRK];
static uint8_t web_step_bank;
static uint8_t web_midi_out_on;
static uint8_t web_voc_arm_next;
static uint16_t web_fx_pad_mask;

typedef struct {
    uint8_t  fx_id, pa, pb, mix;
} web_fx_pad_cfg_t;
static web_fx_pad_cfg_t web_pad_cfg[16];
static uint8_t web_pad_inited;
static struct {
    uint8_t saved_sl, saved_ins, saved_filt;
    int16_t sl[4];
    int16_t ins[5];
    int8_t filt;
} web_pad_bak[NTRK];

static uint32_t web_cmp_state(uint32_t ti)
{
    const web_cmp_slot_t *c = &web_cmp_buf[ti % NTRK];
    return (c->has_a ? 1u : 0u) | (c->showing_a ? 2u : 0u);
}

static void web_cmp_save(uint32_t ti)
{
    track_t *t = &trk[ti];
    web_cmp_slot_t *c = &web_cmp_buf[ti];
    memcpy(c->p, t->p, sizeof c->p);
    c->eng_req = t->eng_req;
    c->preset = t->preset;
    c->user = t->user;
    c->trk_init = trk_init_flag[ti];
    c->duell = ul_ext.duell[ti];
    c->ins2 = ul_ext.ins2[ti];
    c->p6 = ul_ext.p6[ti];
    c->fumi = ul_ext.fumi[ti];
    c->sk = ul_ext.sk[ti];
    c->crv_filt = crv_filt[ti];
    c->lfo2 = lfo2_cfg[ti];
    memcpy(c->fm6, fm6_patch[ti], FP_SIZE);
    c->fm6_slot = fm6_slot[ti];
#ifdef UNLEASHED_UL_HYPER8_STATE_H
    c->h8 = ul_h8_cfg[ti];
#endif
#ifdef UNLEASHED_VAPRO_DSP_DONE
    c->vapro = ul_vapro_cfg[ti];
#endif
    c->has_a = 1u;
    c->showing_a = 0u;
}

static void web_cmp_swap(uint32_t ti)
{
    track_t *t = &trk[ti];
    web_cmp_slot_t *c = &web_cmp_buf[ti];
    uint8_t old_eng = t->eng_req;
    int16_t old_voice = t->p[P_VOICE];
    uint32_t i;

    fm1_irq_off();
    for (i = 0; i < P_COUNT; i++) {
        int16_t v = t->p[i];
        t->p[i] = c->p[i];
        c->p[i] = v;
    }
    {
        uint8_t e = t->eng_req, pr = t->preset, u = t->user, init = trk_init_flag[ti];
        t->eng_req = c->eng_req;
        t->preset = c->preset;
        t->user = c->user;
        trk_init_flag[ti] = c->trk_init;
        c->eng_req = e;
        c->preset = pr;
        c->user = u;
        c->trk_init = init;
    }
    {
        ul_duell_trk_t d = ul_ext.duell[ti];
        ul_ins2_cfg_t ins = ul_ext.ins2[ti];
        ul_p6_cfg_t p6 = ul_ext.p6[ti];
        ul_fumi_trk_t fm = ul_ext.fumi[ti];
        ul_skiff_trk_t sk = ul_ext.sk[ti];
        int8_t cf = crv_filt[ti];
        lfo2_cfg_t l2 = lfo2_cfg[ti];
        ul_ext.duell[ti] = c->duell;
        ul_ext.ins2[ti] = c->ins2;
        ul_ext.p6[ti] = c->p6;
        ul_ext.fumi[ti] = c->fumi;
        ul_ext.sk[ti] = c->sk;
        crv_filt[ti] = c->crv_filt;
        lfo2_cfg[ti] = c->lfo2;
        c->duell = d;
        c->ins2 = ins;
        c->p6 = p6;
        c->fumi = fm;
        c->sk = sk;
        c->crv_filt = cf;
        c->lfo2 = l2;
    }
#ifdef UNLEASHED_UL_HYPER8_STATE_H
    {
        ul_h8_trk_t h8 = ul_h8_cfg[ti];
        ul_h8_cfg[ti] = c->h8;
        c->h8 = h8;
        h8_eff[ti].ok = 0u;
    }
#endif
#ifdef UNLEASHED_VAPRO_DSP_DONE
    {
        ul_vapro_cfg_t vp = ul_vapro_cfg[ti];
        ul_vapro_cfg[ti] = c->vapro;
        c->vapro = vp;
        ul_vapro_dirty = 1u;
    }
#endif
    if (t->eng_req != old_eng || t->p[P_VOICE] != old_voice)
        panic_req |= (uint8_t)(1u << ti);
    fm1_irq_on();

    {
        uint8_t v[FP_SIZE];
        uint8_t sl = fm6_slot[ti];
        memcpy(v, fm6_patch[ti], FP_SIZE);
        fm6_set_patch(ti, c->fm6);
        fm6_slot[ti] = c->fm6_slot;
        fm6_own_ok &= (uint8_t)~(1u << ti);
        memcpy(c->fm6, v, FP_SIZE);
        c->fm6_slot = sl;
    }
    if (t == TSEL)
        sync_reload = 1;
}

static void web_knob_target(uint32_t k, uint32_t *out_ti, uint32_t *out_pid)
{
    uint32_t ti = song.sel % NTRK;
    if (ui.home) {
        int show_lv = home_levels();
        if (k < 4u) {
            if (show_lv) {
                *out_ti = k;
                *out_pid = P_LEVEL;
            } else {
                *out_ti = ti;
                *out_pid = ENGINES[trk[ti].eng_req % NENGINES]->knob[k];
            }
        } else {
            uint32_t k4 = k - 4u;
            if (!show_lv) {
                *out_ti = k4;
                *out_pid = P_LEVEL;
            } else {
                *out_ti = ti;
                *out_pid = ENGINES[trk[ti].eng_req % NENGINES]->knob[k4];
            }
        }
        return;
    }
    if (ui.page >= NPAGES) {
        *out_ti = ti;
        *out_pid = 0xFFu;
        return;
    }
    if (k < 4u) {
        const page_t *pg = &PAGES[ui.page];
        *out_ti = ti;
        *out_pid = (pg->scope == SC_GLOBAL) ? 0xFFu : pg->id[k];
    } else {
        uint32_t cp = ul_lay.comp_page;
        if (cp >= NPAGES)
            cp = ul_companion_page(ui.page);
        if (cp < NPAGES && cp != ui.page && PAGES[cp].scope != SC_GLOBAL) {
            *out_ti = ti;
            *out_pid = PAGES[cp].id[k - 4u];
        } else {
            *out_ti = ti;
            *out_pid = 0xFFu;
        }
    }
}

static uint8_t web_mod_delta(uint32_t kti, uint32_t pid)
{
    if (kti >= NTRK || pid >= P_COUNT)
        return 64u;
    const track_t *kt = &trk[kti];
    const param_desc_t *pd = track_desc(kt, pid);
    int32_t lfo = mulq15(kt->lfo_val, kt->lfo_fade);
    int32_t env_q15 = kt->m_env;
    int32_t delta = 0;
    uint32_t m_slots = ms_n(kt->p);
    uint32_t s_i;

    for (s_i = 0u; s_i < m_slots; s_i++) {
        uint32_t src = ms_src(kt->p, s_i);
        int32_t dst = ms_dst(kt->p, s_i);
        int32_t amt = ms_amt(kt->p, s_i);
        int32_t sv;
        if (!src || !dst || !amt)
            continue;
        sv = mod_tsrc(kt, src, lfo);
        if (dst >= MD_E1 && dst < MD_E1 + 8 && pid == P_E0 + (uint32_t)(dst - MD_E1)) {
            delta += (sv * amt) >> 15;
        } else if ((dst == MD_PAN && pid == P_PAN) || (dst == MD_DIST && pid == P_DIST) ||
                   (dst == MD_CHO && pid == P_CHOR) || (dst == MD_DLY && pid == P_DLY) ||
                   (dst == MD_REV && pid == P_REV) || (dst == MD_RATE && pid == P_LRATE) ||
                   (dst == MD_VIB && pid == P_LD_PIT)) {
            delta += (sv * amt) >> 15;
        } else if (dst == MD_CUT && pd && pd->fmt == F_CUTOFF) {
            delta += (sv * amt) >> 15;
        } else if (dst == MD_PITCH && (pid == P_DETUNE || pid == P_TRANS)) {
            delta += (sv * amt) >> 15;
        } else if (dst == MD_AMP && pid == P_LEVEL) {
            delta += ((sv - 32767) * amt) >> 16;
        } else if (dst == MD_SHP && (pid == P_E1 || pid == P_E2)) {
            delta += (sv * amt) >> 15;
        }
    }
    for (s_i = 0u; s_i < UL_SMAT_SLOTS; s_i++) {
        const ul_smod_slot_t *sl = &ul_smat[kti][s_i];
        int32_t amt, raw, sx, o;
        uint32_t spid;
        if (!sl->src || !sl->dst || (sl->flags & SM_FLG_BYPASS))
            continue;
        amt = sl->amt;
        if (!amt)
            continue;
        raw = sm_read_block_src(kt, kti, sl->src);
        sx = sm_shape_val(raw, sl->curve, sl->pol, sm_src_is_bipolar(sl->src));
        o = (sx * amt) / 100;
        spid = sm_dst_to_pid(sl->dst);
        if (spid == pid || (sl->dst == SM_DST_CUT && pd && pd->fmt == F_CUTOFF) ||
            (sl->dst == SM_DST_PITCH && (pid == P_DETUNE || pid == P_TRANS)) ||
            (sl->dst == SM_DST_SHP && (pid == P_E1 || pid == P_E2))) {
            delta += (o * 63) >> 15;
        }
    }
    if (pd && pd->fmt == F_CUTOFF) {
        if (kt->p[P_ED_FLT])
            delta += (env_q15 * kt->p[P_ED_FLT]) >> 15;
        if (kt->p[P_LD_FLT])
            delta += (lfo * kt->p[P_LD_FLT]) >> 15;
    }
    if (pid == P_DETUNE || pid == P_TRANS) {
        if (kt->p[P_ED_PIT])
            delta += (env_q15 * kt->p[P_ED_PIT]) >> 15;
        if (kt->p[P_LD_PIT])
            delta += (lfo * kt->p[P_LD_PIT]) >> 15;
    }
    if (pid == P_LEVEL && kt->p[P_LD_AMP])
        delta += (lfo * kt->p[P_LD_AMP]) >> 15;

    return (uint8_t)clamp(64 + delta, 0, 127);
}

static uint8_t web_join_dir(uint32_t kti, uint32_t pid)
{
    const param_takeover_t *s;
    if (!ul_takeover_join || kti >= NTRK || pid >= P_COUNT)
        return 0u;
    s = &param_to[kti][pid];
    if (s->caught || !s->have_deck)
        return 0u;
    if (s->deck_val < trk[kti].p[pid])
        return 1u;
    if (s->deck_val > trk[kti].p[pid])
        return 2u;
    return 0u;
}

static uint32_t web_fx_pad_apply(uint32_t action, uint32_t pad)
{
    uint32_t ti = song.sel % NTRK, i;
    track_t *t = &trk[ti];
    if (!web_pad_inited) {
        for (i = 0u; i < 16u; i++) {
            web_pad_cfg[i].fx_id = PF_DEF[i];
            web_pad_cfg[i].pa = 64u;
            web_pad_cfg[i].pb = 64u;
            web_pad_cfg[i].mix = 96u;
        }
        web_pad_inited = 1u;
    }
    if (action > 2u || pad >= 16u)
        return 1u;
    web_fx_pad_cfg_t *cfg = &web_pad_cfg[pad];
    uint32_t was_on = (web_fx_pad_mask >> pad) & 1u;
    uint32_t want_on = action == 0u ? 1u : action == 1u ? 0u : (was_on ^ 1u);
    uint32_t fx_id = cfg->fx_id;
    if (was_on && !want_on) {
        web_fx_pad_mask &= (uint16_t)~(1u << pad);
        if (fx_id < PF_NFX) {
            int shared = 0;
            for (i = 0u; i < 16u; i++)
                if (((web_fx_pad_mask >> i) & 1u) && web_pad_cfg[i].fx_id == fx_id)
                    shared = 1;
            if (!shared)
                perf_held &= ~PF_BIT(fx_id);
            if (fx_id == PF_LPF || fx_id == PF_HPF) {
                int f_shared = 0;
                for (i = 0u; i < 16u; i++)
                    if (((web_fx_pad_mask >> i) & 1u) && (web_pad_cfg[i].fx_id == PF_LPF || web_pad_cfg[i].fx_id == PF_HPF))
                        f_shared = 1;
                if (!f_shared)
                    perf_k[0] = 0;
            }
            if (fx_id == PF_FLG || fx_id == PF_PHS || fx_id == PF_OUP || fx_id == PF_ODN) {
                int d_shared = 0;
                for (i = 0u; i < 16u; i++)
                    if (((web_fx_pad_mask >> i) & 1u) &&
                        (web_pad_cfg[i].fx_id == PF_FLG || web_pad_cfg[i].fx_id == PF_PHS ||
                         web_pad_cfg[i].fx_id == PF_OUP || web_pad_cfg[i].fx_id == PF_ODN))
                        d_shared = 1;
                if (!d_shared)
                    perf_k[3] = 0;
            }
        } else if (fx_id == 32u || fx_id == 33u) {
            int sl_shared = 0;
            for (i = 0u; i < 16u; i++)
                if (((web_fx_pad_mask >> i) & 1u) && (web_pad_cfg[i].fx_id == 32u || web_pad_cfg[i].fx_id == 33u))
                    sl_shared = 1;
            if (!sl_shared && web_pad_bak[ti].saved_sl) {
                t->p[P_SLCR] = web_pad_bak[ti].sl[0];
                t->p[P_SLPAT] = web_pad_bak[ti].sl[1];
                t->p[P_SLRATE] = web_pad_bak[ti].sl[2];
                t->p[P_SLDEPTH] = web_pad_bak[ti].sl[3];
                web_pad_bak[ti].saved_sl = 0u;
            }
        } else if (fx_id == 34u) {
            int frz_shared = 0;
            for (i = 0u; i < 16u; i++)
                if (((web_fx_pad_mask >> i) & 1u) && (web_pad_cfg[i].fx_id == 34u || web_pad_cfg[i].fx_id == PF_FRZ))
                    frz_shared = 1;
            if (!frz_shared)
                perf_held &= ~PF_BIT(PF_FRZ);
        } else if (fx_id == 35u) {
            int dj_shared = 0;
            for (i = 0u; i < 16u; i++)
                if (((web_fx_pad_mask >> i) & 1u) && web_pad_cfg[i].fx_id == 35u)
                    dj_shared = 1;
            if (!dj_shared && web_pad_bak[ti].saved_filt) {
                crv_filt[ti] = web_pad_bak[ti].filt;
                web_pad_bak[ti].saved_filt = 0u;
            }
        }
    }
    if (want_on) {
        web_fx_pad_mask |= (uint16_t)(1u << pad);
        if (fx_id < PF_NFX) {
            perf_held |= PF_BIT(fx_id);
            perf_ord[fx_id] = ++perf_seq;
            if (fx_id == PF_LPF && cfg->mix)
                perf_k[0] = (int8_t)-clamp((int32_t)cfg->mix * 100 / 127, 0, 100);
            else if (fx_id == PF_HPF && cfg->mix)
                perf_k[0] = (int8_t)clamp((int32_t)cfg->mix * 100 / 127, 0, 100);
            if ((fx_id == PF_FLG || fx_id == PF_PHS || fx_id == PF_OUP || fx_id == PF_ODN) && cfg->mix)
                perf_k[3] = (int8_t)clamp((int32_t)cfg->mix * 100 / 127, 0, 100);
        }
    }
    ul_ws_telem.dirty = 1u;
    ui.force = 1;
    return 0u;
}

typedef struct {
    uint8_t  sel_trk;          /* 0..7 */
    uint8_t  engine;           /* TSEL->eng_req */
    uint8_t  preset;           /* TSEL->preset */
    uint8_t  playing;          /* 0/1 */
    uint8_t  rec;              /* song.rec 8-bit mask */
    uint8_t  ahold;            /* P_AHOLD 0/1 */
    uint8_t  cmp_has_a;        /* 0/1 */
    uint8_t  cmp_showing_a;    /* 0/1 */
    uint8_t  mut_undo_avail;   /* 0/1 */
    uint8_t  palette;          /* 0..20 */
    uint8_t  tone;             /* 0..2 */
    uint8_t  step_bank;        /* 0..63 (1024 steps / 16) */
    uint8_t  part_off_mask;    /* 8-bit part off mask */
    int8_t   octave;           /* -3..+3 */
    uint8_t  paused;           /* 0/1 (v5.24) */
    uint8_t  cpu_pct;          /* 0..100 estimated DSP load */
    uint16_t seq_idx;          /* 0..1023 (v5.24) */
    uint16_t bpm_x10;          /* 400..2400 */
    uint16_t fx_pad_mask;      /* 16-bit punch-in FX mask */
    uint16_t seq_len;          /* 1..1024 */
    uint8_t  vu_l;             /* 0..255 */
    uint8_t  vu_r;             /* 0..255 */
    uint16_t pad_reserved;     /* align trk_colors[8] to offset 28 (matches JS decodeWsState) */
    uint16_t trk_colors[8];    /* RGB565 ux.trk[0..7] (fixes v5.24 NTRK=8 overflow!) */
    uint8_t  trk_eng[8];       /* trk[0..7].eng_req */
    uint8_t  step_mask[16];    /* active 16-step bank: bit0=on, bit1=accent, bit2=tie */
    char     lbl[8][8];        /* 8 under-LCD labels */
    uint8_t  val7[8];          /* 8 under-LCD 7-bit values 0..127 */
    uint8_t  mod_delta[8];     /* 8 mod deltas 0..127 (64 = center) */
    uint8_t  join_dir[8];      /* 8 soft-takeover join dirs (0/1/2) */
    int8_t   mac[8];           /* ul_mac_v[sel_trk][0..7] (-100..+100) */
    char     eng_name[16];     /* active engine short name */
    char     preset_name[24];  /* active preset / sound name */
} web_ws_state_t;

_Static_assert(sizeof(web_ws_state_t) == 204u, "web_ws_state_t packed size");
static web_ws_state_t web_ws_st;

EXPORT const uint8_t *web_ws_state(void)
{
    uint32_t ti = song.sel % NTRK;
    uint32_t cmp = web_cmp_state(ti);
    uint32_t base = (uint32_t)(web_step_bank & 63u) * 16u;
    uint32_t k;
    char pbuf[36];

    memset(&web_ws_st, 0, sizeof web_ws_st);
    web_ws_st.sel_trk = (uint8_t)ti;
    web_ws_st.engine = trk[ti].eng_req;
    web_ws_st.preset = trk[ti].preset;
    web_ws_st.playing = song.playing ? 1u : 0u;
    web_ws_st.paused = song.paused ? 1u : 0u;
    web_ws_st.rec = (uint8_t)(song.rec & 0xFFu);
    web_ws_st.ahold = trk[ti].p[P_AHOLD] ? 1u : 0u;
    web_ws_st.cmp_has_a = (uint8_t)(cmp & 1u);
    web_ws_st.cmp_showing_a = (uint8_t)((cmp >> 1) & 1u);
    web_ws_st.mut_undo_avail = ul_mut_undo_avail(ti) ? 1u : 0u;
    web_ws_st.palette = (uint8_t)(palette_cur() & 0xFFu);
    web_ws_st.tone = (uint8_t)(ux.tone % 3u);
    web_ws_st.seq_idx = (uint16_t)(trk[ti].seq_idx % NSTEP);
    web_ws_st.step_bank = (uint8_t)(web_step_bank & 63u);
    web_ws_st.part_off_mask = (uint8_t)(parts_off_mask() & 0xFFu);
    web_ws_st.octave = song.octave;
    web_ws_st.bpm_x10 = (uint16_t)(clamp(song.g[G_BPM], 40, 240) * 10);
    web_ws_st.fx_pad_mask = web_fx_pad_mask;
    web_ws_st.seq_len = (uint16_t)clamp(trk[ti].p[P_SLEN], 1, NSTEP);
    web_ws_st.vu_l = (uint8_t)clamp((int32_t)(out_l[0] >= 0.0f ? out_l[0] * 255.0f : -out_l[0] * 255.0f), 0, 255);
    web_ws_st.vu_r = (uint8_t)clamp((int32_t)(out_r[0] >= 0.0f ? out_r[0] * 255.0f : -out_r[0] * 255.0f), 0, 255);
    web_ws_st.cpu_pct = 0u;

    for (k = 0u; k < NTRK && k < 8u; k++) {
        web_ws_st.trk_colors[k] = ux.trk[k];
        web_ws_st.trk_eng[k] = trk[k].eng_req;
    }
    for (k = 0u; k < 16u; k++) {
        const step_t *st = &trk[ti].step[(base + k) % NSTEP];
        uint8_t bits = 0u;
        if (step_on(st))
            bits |= 1u;
        if ((st->flags & SF_ACCENT) || st->acc)
            bits |= 2u;
        if (st->time == ST_TIE)
            bits |= 4u;
        web_ws_st.step_mask[k] = bits;
    }
    for (k = 0u; k < 8u; k++) {
        uint32_t kti = ti, kpid = 0xFFu;
        str_cpy(web_ws_st.lbl[k], ul_ws_telem.slot[k].lbl, 8);
        web_ws_st.val7[k] = (uint8_t)(ul_ws_telem.slot[k].val7 & 0x7Fu);
        web_knob_target(k, &kti, &kpid);
        web_ws_st.mod_delta[k] = web_mod_delta(kti, kpid);
        web_ws_st.join_dir[k] = web_join_dir(kti, kpid);
        web_ws_st.mac[k] = ul_mac_v[ti][k];
    }
    str_cpy(web_ws_st.eng_name, ENGINES[trk[ti].eng_req % NENGINES]->name, sizeof web_ws_st.eng_name);
    sound_name(&trk[ti], pbuf);
    str_cpy(web_ws_st.preset_name, pbuf[0] ? pbuf : "INIT", sizeof web_ws_st.preset_name);
    return (const uint8_t *)&web_ws_st;
}

EXPORT uint32_t web_ws_state_bytes(void) { return (uint32_t)sizeof(web_ws_state_t); }

/* v5.24 Web UI Exports: Transport Pause/Resume/Stop, MW Range, Bytebeat Live Expr */
EXPORT void web_transport(uint32_t cmd)
{
    if (cmd >= 1u && cmd <= 5u)
        transport_req = (uint8_t)cmd;
}

EXPORT int32_t web_bytebeat_expr(const uint8_t *ptr, uint32_t len)
{
    char buf[96];
    uint32_t n = len > 95u ? 95u : len;
    if (!ptr || n == 0u) return 1;
    memcpy(buf, ptr, n);
    buf[n] = '\0';
    return (int32_t)ul_bytebeat_set_expr(buf);
}

EXPORT void web_mw_range_set(uint32_t pct)
{
    ul_mw_range_pct = (uint8_t)(pct > 200u ? 200u : pct);
}

EXPORT void web_select_track(uint32_t t)
{
    uint32_t ti = t % NTRK;
    char pb[4] = {(char)('1' + ti), 0, 0, 0};
    track_select(ti);
    ui_say("PART ", pb);
    ui.force = 1;
}

EXPORT void web_step_engine(int32_t dir)
{
    uint32_t cur = TSEL->eng_req % NENGINES;
    uint32_t r = eng_rank(cur);
    int32_t step = dir >= 0 ? 1 : -1;
    uint32_t k, target = cur;
    for (k = 1u; k <= NENG_SHOWN; k++) {
        uint32_t cand = eng_vis((uint32_t)(((int32_t)r + step * (int32_t)k + (int32_t)NENG_SHOWN * 2) % (int32_t)NENG_SHOWN));
        if (eng_ok(cand)) {
            target = cand;
            break;
        }
    }
    set_engine(target);
    ui_say("ENG: ", ENGINES[TSEL->eng_req % NENGINES]->name);
    ui.force = 1;
}

EXPORT void web_knob8(uint32_t k, int32_t delta, uint32_t macro_mode)
{
    if (!delta)
        return;
    if (macro_mode) {
        uint32_t ti = song.sel % NTRK;
        uint32_t m = k & 7u;
        int8_t prev = ul_mac_v[ti][m];
        int8_t nv = (int8_t)clamp((int32_t)prev + delta * 4, -100, 100);
        ul_mac_v[ti][m] = nv;
        ul_tape_on_macro_edit(ti, m, prev, nv);
        ui.force = 1;
        return;
    }
    if (k < 4u) {
        web_enc(EN_K1 + k, delta);
    } else if (k < 8u) {
        (void)ul_edit_row2_knob(k - 4u, delta);
        ui.force = 1;
    }
}

EXPORT uint32_t web_ws_action(uint32_t op, uint32_t a0, uint32_t a1)
{
    uint32_t ti = song.sel % NTRK;
    uint32_t rc = 0u;

    switch (op) {
    case 0u: { /* LATCH */
        track_t *t = TSEL;
        t->p[P_AHOLD] = (a0 <= 1u) ? (int16_t)a0 : (t->p[P_AHOLD] ? 0 : 1);
        ui_message(t->p[P_AHOLD] ? "ARP LATCH ON" : "ARP LATCH OFF");
        break;
    }
    case 1u: /* TAP */
        if (song.g[G_CLOCK])
            rc = 1u;
        glo_tap();
        break;
    case 2u: /* MUTATE */
        ui.mph_pos = 0u;
        ul_ext.mph_wild = 0u;
        mph_mutate();
        break;
    case 3u: /* UNDO */
        if (!ul_mut_undo())
            rc = 1u;
        break;
    case 4u: /* CMP_TAP: a0=0 tap(save if none else swap), 1=save A, 3=clear */
        if (a0 == 1u) {
            web_cmp_save(ti);
            ui_message("CMP A SAVED");
        } else if (a0 == 3u) {
            if (web_cmp_buf[ti].has_a && web_cmp_buf[ti].showing_a)
                web_cmp_swap(ti);
            web_cmp_buf[ti].has_a = 0u;
            web_cmp_buf[ti].showing_a = 0u;
            ui_message("CMP CLEARED");
        } else if (!web_cmp_buf[ti].has_a) {
            web_cmp_save(ti);
            ui_message("CMP A SAVED");
        } else {
            web_cmp_swap(ti);
            web_cmp_buf[ti].showing_a ^= 1u;
            ui_message(web_cmp_buf[ti].showing_a ? "CMP: A" : "CMP: B");
        }
        break;
    case 5u: /* RST_PAGE */
        rc = ul_reset_apply(ti, a0 <= 2u ? a0 : 0u);
        ui_message(a0 == 2u ? "PATCH RESET" : "PAGE RESET");
        break;
    case 6u: /* PANIC */
        for (uint32_t p = 0u; p < NTRK; p++) {
            panic_req |= (uint8_t)(1u << p);
            part_silence_track(p);
        }
        fx_flush_req = 1;
        perf_held = 0;
        perf_latched = 0;
        perf_k[0] = perf_k[1] = perf_k[2] = perf_k[3] = 0;
        web_fx_pad_mask = 0;
        ui_message("PANIC");
        break;
    case 7u: /* FX_PAD */
        rc = web_fx_pad_apply(a1, a0);
        break;
    case 8u: /* PALETTE_SET */
        palette_choose(a0 % NPALETTES);
        break;
    case 9u: /* TONE_SET */
        menu_put(MI_TONE, a0 % 3u);
        break;
    case 10u: { /* STEP_TOGGLE(bank16*16+idx) */
        uint32_t idx = a0 % NSTEP;
        step_t *st = &trk[ti].step[idx];
        web_step_bank = (uint8_t)((idx >> 4) & 63u);
        if (a1 == 1u) {
            if (step_on(st))
                st->flags ^= SF_ACCENT;
        } else if (drum_track(&trk[ti])) {
            grid_hit(&trk[ti], idx, ui.lane % NLANE, 2u);
        } else if (step_on(st)) {
            step_clear(st);
        } else {
            step_clear(st);
            st->time = ST_NOTE;
            st->n = 1;
            st->note[0] = last_note ? last_note : 60u;
            st->vel = 100;
        }
        ui.cursor = (uint16_t)(idx & 1023u);
        break;
    }
    case 11u: { /* PART_TOGGLE */
        uint32_t target = a0 < NTRK ? a0 : ti;
        if (!parts_set_off(target, !part_off(target)))
            rc = 1u;
        break;
    }
    case 12u: /* STEP_BANK_SET */
        web_step_bank = (uint8_t)(a0 & 63u);
        ui.bank = web_step_bank;
        break;
    case 13u: /* XYZ_SET: a0=255 release spring, else x=a0(0..127), y=a1(0..127) */
        if (a0 == 255u) {
            if (!ul_xyz_cfg[ti].hold) {
                ul_xyz_cfg[ti].z = 0u;
                if (ul_xyz_cfg[ti].x_off || ul_xyz_cfg[ti].y_off)
                    ul_xyz_spring[ti] = 1u;
            }
        } else {
            ul_xyz_spring[ti] = 0u;
            ul_xyz_cfg[ti].x_off = (int8_t)clamp((int32_t)(a0 & 127u) - 64, -64, 63);
            ul_xyz_cfg[ti].y_off = (int8_t)clamp((int32_t)(a1 & 127u) - 64, -64, 63);
            ul_xyz_cfg[ti].z = 127u;
        }
        break;
    case 14u: /* PLAY_NOTE: a0=note(0..127), a1=vel(0=off, 1..127=on) */
        if (a1)
            input_on(&trk[ti], a0 & 127u, a1 & 127u);
        else
            input_off(&trk[ti], a0 & 127u);
        break;
    case 15u: /* VOC_DECK_CTL: a0=0 toggle play, 1=arm next WAV/audio & select VOC_FILE, 2=toggle loop, 3=toggle auto_trig */
        if (a0 == 1u) {
            web_voc_arm_next = 1u;
            ul_voc_cfg[ti].src = VOC_FILE;
            if (ul_voc_cfg[ti].mix == 0u)
                ul_voc_cfg[ti].mix = 100u;
        } else if (a0 == 0u) {
            if (ul_voc_file.loaded)
                ul_voc_file.playing ^= 1u;
        } else if (a0 == 2u) {
            ul_voc_file.loop ^= 1u;
        } else if (a0 == 3u) {
            ul_voc_file.auto_trig ^= 1u;
        }
        break;
    default:
        rc = 1u;
        break;
    }
    ui.force = 1;
    return rc;
}

EXPORT uint8_t *web_smf_buf(void) { return ul_smf_rx_buf; }
EXPORT uint32_t web_smf_buf_cap(void) { return UL_SMF_SYX_CAP; }

EXPORT int32_t web_smf_load(const uint8_t *ptr, uint32_t len)
{
    ul_smf_import_opts_t mopts;
    ul_smf_info_t minfo;
    int ir;
    if (!ptr || len < 14u || len > UL_SMF_SYX_CAP)
        return -1;
    memset(&minfo, 0, sizeof minfo);
    ul_smf_import_defaults(&mopts);
    ir = ul_smf_import(ptr, len, &mopts, &minfo);
    if (ir == 0) {
        char msg[24];
        snprintf(msg, sizeof msg, "MIDI %uT %uBPM", (unsigned)minfo.eff_tracks, (unsigned)minfo.bpm);
        ui_message(msg);
        ul_ws_telem.dirty = 1u;
        ui.force = 1;
    }
    return (int32_t)ir;
}

#if defined(__wasm32__) || defined(__EMSCRIPTEN__)
#define WEB_FILE_BUF_CAP (16u * 1024u * 1024u)
#else
#define WEB_FILE_BUF_CAP (1024u * 1024u)
#endif
static uint8_t web_file_staging[WEB_FILE_BUF_CAP];

EXPORT uint8_t *web_file_buf(void) { return web_file_staging; }
EXPORT uint32_t web_file_buf_cap(void) { return (uint32_t)sizeof(web_file_staging); }

EXPORT int32_t web_sf2_load(const uint8_t *ptr, uint32_t len, int32_t preset_idx)
{
#ifdef UNLEASHED_UL_MULTISAMPLE_H
    uint32_t npres = 0u;
    int nz;
    if (!ptr || len < 24u)
        return -1;
    nz = ul_sf2_load_from_memory(ptr, len, (int)preset_idx, &npres);
    if (nz <= 0) {
        ui_message("SF2 LOAD ERR");
        return -1;
    }
    ul_sfz_bank.manual_load = 1u;
    str_cpy(ul_sfz_bank.source_file, "WEB_UPLOAD.sf2", UL_SFZ_PATH_LEN);
    fs1_sfz_pump_active = 0u;
    if (TSEL->eng_req % NENGINES == ENGI_GRNSM) {
        TSEL->p[P_E1] = 12; /* SFZ1 */
    } else {
        if (TSEL->eng_req % NENGINES != ENGI_SAMPLE)
            set_engine(ENGI_SAMPLE);
        TSEL->p[P_E0] = SMP_NALL; /* SF2/Z slot */
    }
    {
        char msg[24];
        snprintf(msg, sizeof msg, "SF2 %dZ %uP", nz, (unsigned)npres);
        ui_message(msg);
    }
    ul_ws_telem.dirty = 1u;
    ui.force = 1;
    return (int32_t)nz;
#else
    (void)ptr; (void)len; (void)preset_idx;
    return -1;
#endif
}

static int web_wav_has_clm(const uint8_t *buf, uint32_t len)
{
    uint32_t pos = 12u;
    if (len < 44u || memcmp(buf, "RIFF", 4) != 0 || memcmp(buf + 8, "WAVE", 4) != 0)
        return 0;
    while (pos + 8u <= len) {
        uint32_t csz = (uint32_t)buf[pos + 4u] | ((uint32_t)buf[pos + 5u] << 8) |
                       ((uint32_t)buf[pos + 6u] << 16) | ((uint32_t)buf[pos + 7u] << 24);
        if (memcmp(buf + pos, "clm ", 4) == 0)
            return 1;
        if (csz > len - (pos + 8u))
            break;
        pos += 8u + ((csz + 1u) & ~1u);
    }
    return 0;
}

static int web_is_voc_audio_magic(const uint8_t *ptr, uint32_t len)
{
    if (!ptr || len < 4u)
        return 0;
    if (memcmp(ptr, "fLaC", 4) == 0 || memcmp(ptr, "OggS", 4) == 0 ||
        memcmp(ptr, "ID3", 3) == 0 || (ptr[0] == 0xFFu && (ptr[1] & 0xE0u) == 0xE0u))
        return 1;
    return 0;
}

EXPORT int32_t web_voc_load_audio(const uint8_t *ptr, uint32_t len)
{
    int rc;
    if (!ptr || len < 16u)
        return -1;
    rc = ul_voc_load_audio_mem(ptr, len, "WEBAUDIO");
    if (rc > 0) {
        uint32_t ti = song.sel % NTRK;
        char msg[24];
        ul_voc_cfg[ti].src = VOC_FILE;
        if (ul_voc_cfg[ti].mix == 0u)
            ul_voc_cfg[ti].mix = 100u;
        snprintf(msg, sizeof msg, "VOC %s %.1fs",
                 ul_voc_file.fmt_tag[0] ? ul_voc_file.fmt_tag : "AUD",
                 (double)ul_voc_file.len / 44100.0);
        ui_message(msg);
        ul_ws_telem.dirty = 1u;
        ui.force = 1;
        return (int32_t)rc;
    }
    ui_message("VOC LOAD ERR");
    return -1;
}

EXPORT int32_t web_wav_load(const uint8_t *ptr, uint32_t len)
{
    uint32_t ti = song.sel % NTRK;
    if (!ptr || len < 16u)
        return -1;
    if (web_voc_arm_next || web_is_voc_audio_magic(ptr, len) ||
        (!web_wav_has_clm(ptr, len) && TSEL->eng_req % NENGINES != ENGI_DWAVE &&
         (ul_voc_cfg[ti].src == VOC_FILE || ui.page == GR_VOCOD))) {
        web_voc_arm_next = 0u;
        return web_voc_load_audio(ptr, len);
    }
    if ((ptr[0] == 'v' && ptr[1] == 'a' && ptr[2] == 'w' && ptr[3] == 't') ||
        (len == sizeof(dwv_wt_obj_t) && ptr[0] == DWV_WT_VER && ptr[1] == DWV_F && ptr[2] == DWV_H && !ptr[3]) ||
        TSEL->eng_req % NENGINES == ENGI_DWAVE ||
        web_wav_has_clm(ptr, len)) {
        uint32_t slot = (TSEL->eng_req % NENGINES == ENGI_DWAVE && (uint32_t)TSEL->p[P_E0] >= DWV_NTF)
                      ? ((uint32_t)TSEL->p[P_E0] - DWV_NTF) % DWV_NU : 0u;
        if (dwv_import_surge_wt(slot, ptr, len, "WEBWT") ||
            dwv_set_user_wt(slot, ptr, len) ||
            dwv_import_wav(slot, ptr, len, "WEBWAV")) {
            if (TSEL->eng_req % NENGINES != ENGI_DWAVE)
                set_engine(ENGI_DWAVE);
            TSEL->p[P_E0] = (int16_t)(DWV_NTF + slot);
            ui_message("WTABLE LOADED");
            ul_ws_telem.dirty = 1u;
            ui.force = 1;
            return (int32_t)slot;
        }
        if (TSEL->eng_req % NENGINES == ENGI_DWAVE) {
            ui_message("WTABLE ERR");
            return -1;
        }
    }
    {
        uint32_t slot = (TSEL->eng_req % NENGINES == ENGI_GRNSM &&
                         TSEL->p[P_E1] >= 8 && TSEL->p[P_E1] < 8 + (int32_t)UL_USR_SMP_SLOTS)
                      ? ((uint32_t)TSEL->p[P_E1] - 8u) % UL_USR_SMP_SLOTS : 0u;
        if (ul_usr_import_wav(slot, ptr, len, "WEBWAV")) {
            if (TSEL->eng_req % NENGINES != ENGI_GRNSM) {
                set_engine(ENGI_GRNSM);
                TSEL->p[P_E0] = 0; /* SAMPLE mode */
            }
            TSEL->p[P_E1] = (int16_t)(8u + slot);
            ui_message("SAMPLE LOADED");
            ul_ws_telem.dirty = 1u;
            ui.force = 1;
            return (int32_t)slot;
        }
    }
    ui_message("WAV LOAD ERR");
    return -1;
}

EXPORT void web_midi_out_enable(uint32_t on)
{
    web_midi_out_on = on ? 1u : 0u;
    usb.config = web_midi_out_on;
    if (!on)
        mo_r = mo_w;
}

EXPORT uint32_t web_midi_out_pop(void)
{
    uint32_t pkt;
    if (mo_r == mo_w)
        return 0u;
    pkt = midi_out_q[mo_r % MQ];
    mo_r++;
    return pkt;
}
#endif

