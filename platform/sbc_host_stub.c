/* SPDX-License-Identifier: GPL-3.0-only */
/* FrankenLucca Unleashed — ARM64 Linux SBC & Portable Host Reference Stub (Lote 0A)
 *
 * Demonstrates headless + 480x360 RGB565 framebuffer boot over fm1core ABI 6:
 *   - Multi-core futex/Win32 worker pool (fl_mc_posix / MC_WORKERS)
 *   - Dynamic .fm1core loader (dlopen on POSIX, LoadLibraryA on Windows)
 *   - Stereo float32 audio pull (ready for 2027 ALSA / PipeWire integration)
 *   - 3-byte MIDI input helper (ready for ALSA Seq / PipeWire MIDI)
 *   - Linux XDG (~/.local/share/frankenlucca) fs1 host storage hooks
 *   - 480x360 RGB565 BE surface hook (ready for 2027 DRM/KMS / SDL2) */

#if defined(_WIN32) && !defined(_CRT_SECURE_NO_WARNINGS)
#define _CRT_SECURE_NO_WARNINGS
#endif
#if !defined(_WIN32) && !defined(_POSIX_C_SOURCE)
#define _POSIX_C_SOURCE 200809L
#endif

#include "fl_hal.h"
#include "fl_mc_posix.h"

#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#if defined(_WIN32)
#  ifndef WIN32_LEAN_AND_MEAN
#    define WIN32_LEAN_AND_MEAN
#  endif
#  include <direct.h>
#  include <windows.h>
#  define fl_mkdir_p(p) _mkdir(p)
#else
#  include <dlfcn.h>
#  include <errno.h>
#  include <sys/stat.h>
#  include <sys/types.h>
#  define fl_mkdir_p(p) mkdir((p), 0755)
#endif

/* ------------------------------------------- ABI 6 core & fb1 types --- */
#define FM1CORE_ABI     6u
#define FM1P_LCD_W      240u
#define FM1P_LCD_H      240u
#define FM1P_FS         44100u
#define FM1P_BLOCK      128u
#define FM1P_NKEY       27u
#define FM1P_NB         14u
#define FM1P_NENC       7u
#define FM1P_NE         8u
#define FM1P_NCOL       11u
#define FM1P_NLINE      4u

#define FL_FB1_MAGIC    0x31424652u /* 'RFB1' */
#define FL_SBC_FB_W     480u
#define FL_SBC_FB_H     360u

typedef struct {
    volatile uint32_t keys, buttons;
    volatile uint32_t keys_tap, buttons_tap;
    volatile int32_t  enc[FM1P_NENC];
    volatile int32_t  master;
    volatile uint8_t  key_vel[FM1P_NKEY];
    volatile uint8_t  key_lean[FM1P_NKEY];
    uint8_t           led[FM1P_NCOL][FM1P_NLINE];
    uint8_t           led_play_green;
    uint16_t          lcd[FM1P_LCD_W * FM1P_LCD_H];
    volatile uint32_t lcd_writes;
    uint8_t           btn_id[FM1P_NB];
    uint8_t           enc_id[FM1P_NE - 1u];
    int8_t            enc_dir[FM1P_NE - 1u];
    uint8_t           ready;
} fm1panel_t;

typedef struct fm1core_s {
    uint32_t    abi_version;
    const char *id, *name, *version, *source_url, *family, *license, *gated;
    uint32_t    flash_size;
    const char *button_names[FM1P_NB];
    const void *params;
    uint32_t    nparams;
    fm1panel_t *panel;
    const int8_t *keymap;
    void (*options)(const char *flash_path, int no_flash, int save_on_exit, int headless);
    int  (*boot_options)(int fail, const char *reason, int stage);
    void (*init)(int demo);
    void (*tick)(uint32_t ms);
    void (*frame)(void);
    void (*idle)(void);
    void (*audio)(int16_t *stereo, uint32_t frames);
    int  (*midi_in)(uint32_t pkt);
    int  (*midi_out_take)(uint32_t *pkt);
    void (*dump)(void);
    void (*stats)(uint32_t *shed, uint32_t *cpu_pct);
    void (*ui_info)(char *buf, uint32_t n);
    void (*shutdown)(void);
    int  (*halted)(void);
    int  (*flash_stage)(const uint8_t *bytes, uint32_t n);
    uint8_t *(*flash)(void);
    uint32_t (*flash_dirty)(void);
    int  (*flash_sync)(void);
    uint32_t (*param_epoch)(void);
    int32_t  (*knob_target)(int role);
    const char *credits;
} fm1core_t;

typedef struct {
    uint32_t magic;
    uint32_t version;
    uint16_t max_w, max_h, width, height, stride, pad;
    uint32_t writes, flags;
    const uint16_t *px;
} fm1core_fb_info_t;

typedef int32_t (*fm1_fs_req_fn)(int32_t, const char *, int32_t, int64_t, void *, int32_t, void *);
typedef int32_t (*fm1_fs_poll_fn)(int32_t, void *);
typedef void    (*fm1_fs_cancel_fn)(int32_t, void *);
typedef int32_t (*fm1_fs_changed_fn)(void *);
typedef void    (*fm1_fs_apply_fn)(void *);

typedef const fm1core_t *(*fm1core_get_fn)(uint32_t abi);
typedef const fm1core_fb_info_t *(*fm1core_fb_fn)(void);
typedef void (*fm1core_set_fs_host_fn)(void *, fm1_fs_req_fn, fm1_fs_poll_fn,
                                       fm1_fs_cancel_fn, fm1_fs_changed_fn, fm1_fs_apply_fn);
typedef int32_t (*fm1core_i32_fn)(void);

/* ------------------------------------------- XDG fs1 storage stubs --- */
enum {
    FL_FS1_STAT = 1, FL_FS1_LIST = 2, FL_FS1_READ = 3,
    FL_FS1_WRITE = 4, FL_FS1_DELETE = 5, FL_FS1_MKDIR = 6
};
enum {
    FL_FS1_OK = 0, FL_FS1_ENOENT = -2, FL_FS1_EACCES = -3, FL_FS1_EIO = -4
};

typedef struct {
    char     root[512];
    int32_t  last_rc;
    uint32_t ops_count;
} fl_sbc_fs_ctx_t;

static void fl_sbc_xdg_root(char *out, size_t cap)
{
#if defined(_WIN32)
    const char *base = getenv("LOCALAPPDATA");
    if (!base || !base[0])
        base = ".";
    snprintf(out, cap, "%s\\frankenlucca", base);
#else
    const char *xdg = getenv("XDG_DATA_HOME");
    if (xdg && xdg[0]) {
        snprintf(out, cap, "%s/frankenlucca", xdg);
    } else {
        const char *home = getenv("HOME");
        snprintf(out, cap, "%s/.local/share/frankenlucca", (home && home[0]) ? home : "/tmp");
    }
#endif
}

static int fl_sbc_fs_resolve(const fl_sbc_fs_ctx_t *ctx, const char *rel,
                             int32_t rel_len, char *out, size_t cap)
{
    char clean[256];
    int32_t n;
    if (!ctx || !rel || rel_len <= 0 || rel_len >= (int32_t)sizeof(clean))
        return 0;
    memcpy(clean, rel, (size_t)rel_len);
    clean[rel_len] = '\0';
    if (strstr(clean, "..") != NULL)
        return 0;
    n = snprintf(out, cap, "%s/%s", ctx->root, clean[0] == '/' ? clean + 1 : clean);
    return (n > 0 && (size_t)n < cap);
}

static int32_t fl_sbc_fs_request(int32_t op, const char *path, int32_t path_len,
                                 int64_t offset, void *buf, int32_t len, void *uctx)
{
    fl_sbc_fs_ctx_t *ctx = (fl_sbc_fs_ctx_t *)uctx;
    char full[768];
    (void)offset;
    if (!ctx || !fl_sbc_fs_resolve(ctx, path, path_len, full, sizeof full))
        return FL_FS1_EACCES;
    ctx->ops_count++;
    switch (op) {
    case FL_FS1_MKDIR:
        (void)fl_mkdir_p(ctx->root);
        (void)fl_mkdir_p(full);
        ctx->last_rc = FL_FS1_OK;
        return 1;
    case FL_FS1_STAT: {
        FILE *f = fopen(full, "rb");
        if (!f) { ctx->last_rc = FL_FS1_ENOENT; return 1; }
        fclose(f);
        ctx->last_rc = FL_FS1_OK;
        return 1;
    }
    case FL_FS1_READ: {
        FILE *f = fopen(full, "rb");
        size_t got;
        if (!f || !buf || len < 0) { if (f) fclose(f); ctx->last_rc = FL_FS1_ENOENT; return 1; }
        got = fread(buf, 1u, (size_t)len, f);
        fclose(f);
        ctx->last_rc = (int32_t)got;
        return 1;
    }
    case FL_FS1_WRITE: {
        FILE *f = fopen(full, "wb");
        size_t put;
        if (!f || !buf || len < 0) { if (f) fclose(f); ctx->last_rc = FL_FS1_EIO; return 1; }
        put = fwrite(buf, 1u, (size_t)len, f);
        fclose(f);
        ctx->last_rc = (put == (size_t)len) ? (int32_t)put : FL_FS1_EIO;
        return 1;
    }
    case FL_FS1_DELETE:
        ctx->last_rc = (remove(full) == 0) ? FL_FS1_OK : FL_FS1_ENOENT;
        return 1;
    default:
        ctx->last_rc = FL_FS1_EIO;
        return 1;
    }
}

static int32_t fl_sbc_fs_poll(int32_t id, void *uctx)
{
    fl_sbc_fs_ctx_t *ctx = (fl_sbc_fs_ctx_t *)uctx;
    (void)id;
    return ctx ? ctx->last_rc : FL_FS1_EIO;
}

static void fl_sbc_fs_cancel(int32_t id, void *uctx) { (void)id; (void)uctx; }
static int32_t fl_sbc_fs_changed(void *uctx) { (void)uctx; return 0; }
static void fl_sbc_fs_apply(void *uctx) { (void)uctx; }

/* ------------------------ 480x360 RGB565 surface & audio/MIDI hooks --- */
typedef struct {
    uint16_t width;
    uint16_t height;
    uint32_t writes;
    uint16_t rgb565_be[FL_SBC_FB_W * FL_SBC_FB_H];
} fl_sbc_surface_t;

static void fl_sbc_surface_sync(fl_sbc_surface_t *surf, const fm1core_fb_info_t *fb,
                                const fm1panel_t *panel)
{
    if (!surf)
        return;
    if (fb && fb->magic == FL_FB1_MAGIC && fb->px && fb->width > 0u && fb->height > 0u) {
        uint16_t w = fb->width <= FL_SBC_FB_W ? fb->width : (uint16_t)FL_SBC_FB_W;
        uint16_t h = fb->height <= FL_SBC_FB_H ? fb->height : (uint16_t)FL_SBC_FB_H;
        uint16_t y;
        for (y = 0u; y < h; y++)
            memcpy(&surf->rgb565_be[(size_t)y * w], &fb->px[(size_t)y * fb->stride], (size_t)w * 2u);
        surf->width = w;
        surf->height = h;
        surf->writes = fb->writes;
    } else if (panel) {
        surf->width = (uint16_t)FM1P_LCD_W;
        surf->height = (uint16_t)FM1P_LCD_H;
        memcpy(surf->rgb565_be, panel->lcd, FM1P_LCD_W * FM1P_LCD_H * sizeof(uint16_t));
        surf->writes = panel->lcd_writes;
    }
}

static void fl_sbc_pull_audio_f32(const fm1core_t *core, float *out_f32_interleaved,
                                    uint32_t frames)
{
    int16_t pcm[FM1P_BLOCK * 2u];
    uint32_t done = 0u;
    if (!core || !core->audio || !out_f32_interleaved)
        return;
    while (done < frames) {
        uint32_t chunk = (frames - done >= FM1P_BLOCK) ? FM1P_BLOCK : (frames - done);
        uint32_t i;
        core->audio(pcm, FM1P_BLOCK);
        for (i = 0u; i < chunk * 2u; i++)
            out_f32_interleaved[(done * 2u) + i] = (float)pcm[i] * (1.0f / 32768.0f);
        done += chunk;
    }
}

static int fl_sbc_midi_in(const fm1core_t *core, uint8_t status, uint8_t d1, uint8_t d2)
{
    uint32_t pkt;
    if (!core || !core->midi_in)
        return 0;
    pkt = (uint32_t)status | ((uint32_t)d1 << 8) | ((uint32_t)d2 << 16);
    return core->midi_in(pkt);
}

/* ------------------------------------------- Dynamic .fm1core loader --- */
typedef struct {
    void                 *dl;
    const fm1core_t      *core;
    fm1core_fb_fn         fb_fn;
    fm1core_i32_fn        mc_workers_fn;
} fl_sbc_module_t;

static int fl_sbc_open_core(const char *path, fl_sbc_module_t *mod)
{
    fm1core_get_fn get_fn;
    memset(mod, 0, sizeof *mod);
#if defined(_WIN32)
    mod->dl = (void *)LoadLibraryA(path);
    if (!mod->dl)
        return 0;
    get_fn = (fm1core_get_fn)(void *)GetProcAddress((HMODULE)mod->dl, "fm1core_get");
    mod->fb_fn = (fm1core_fb_fn)(void *)GetProcAddress((HMODULE)mod->dl, "fm1core_fb");
    mod->mc_workers_fn = (fm1core_i32_fn)(void *)GetProcAddress((HMODULE)mod->dl, "fm1core_mc_workers");
#else
    mod->dl = dlopen(path, RTLD_NOW);
    if (!mod->dl)
        return 0;
    get_fn = (fm1core_get_fn)dlsym(mod->dl, "fm1core_get");
    mod->fb_fn = (fm1core_fb_fn)dlsym(mod->dl, "fm1core_fb");
    mod->mc_workers_fn = (fm1core_i32_fn)dlsym(mod->dl, "fm1core_mc_workers");
#endif
    if (!get_fn)
        return 0;
    mod->core = get_fn(FM1CORE_ABI);
    return mod->core != NULL;
}

static void fl_sbc_close_core(fl_sbc_module_t *mod)
{
    if (!mod || !mod->dl)
        return;
#if defined(_WIN32)
    FreeLibrary((HMODULE)mod->dl);
#else
    dlclose(mod->dl);
#endif
    memset(mod, 0, sizeof *mod);
}

/* -------------------------------------------------- Self-test & main --- */
static uint32_t g_test_slots[FL_MC_MAX_WORKERS];

static void fl_test_worker_job(uintptr_t idx)
{
    uint32_t i = (uint32_t)idx;
    if (i < FL_MC_MAX_WORKERS)
        g_test_slots[i] = (i + 1u) * 111u;
}

static void fl_test_c1_job(uint32_t arg)
{
    g_test_slots[0] += arg;
}

static int fl_sbc_self_test(void)
{
    fl_mc_telemetry_t telem;
    fl_sbc_fs_ctx_t fs_ctx;
    fl_sbc_surface_t *surf;
    fm1panel_t panel;
    fm1core_fb_info_t fb;
    uint32_t i, nw;
    char resolved[768];

    fl_mc_init();
    nw = MC_WORKERS();
    fl_mc_get_telemetry(&telem);
    printf("[self-test] MC online=%u workers=%u cores=%d big=%d pinned=%d adpf=%d\n",
           telem.online, telem.workers, telem.cores, telem.big_cores,
           telem.big_pinned, telem.adpf_active);
    if (telem.adpf_active != 0) {
        fprintf(stderr, "FAIL: adpf_active must be 0 on non-Android host\n");
        fl_mc_shutdown();
        return 1;
    }

    memset(g_test_slots, 0, sizeof g_test_slots);
    for (i = 0u; i < nw; i++) {
        if (!MC_SUBMIT(fl_test_worker_job, (uintptr_t)i)) {
            fprintf(stderr, "FAIL: MC_SUBMIT(%u) returned 0\n", i);
            fl_mc_shutdown();
            return 1;
        }
    }
    MC_WAIT_ALL();
    for (i = 0u; i < nw; i++) {
        if (g_test_slots[i] != (i + 1u) * 111u) {
            fprintf(stderr, "FAIL: slot %u result=%u\n", i, g_test_slots[i]);
            fl_mc_shutdown();
            return 1;
        }
    }

    if (C1_ON()) {
        uint32_t before = g_test_slots[0];
        if (!C1_RUN(fl_test_c1_job, 42u)) {
            fprintf(stderr, "FAIL: C1_RUN returned 0\n");
            fl_mc_shutdown();
            return 1;
        }
        C1_WAIT();
        if (g_test_slots[0] != before + 42u) {
            fprintf(stderr, "FAIL: C1_RUN delta mismatch\n");
            fl_mc_shutdown();
            return 1;
        }
    }

    memset(&fs_ctx, 0, sizeof fs_ctx);
    fl_sbc_xdg_root(fs_ctx.root, sizeof fs_ctx.root);
    if (fl_sbc_fs_resolve(&fs_ctx, "../escape", 9, resolved, sizeof resolved) != 0) {
        fprintf(stderr, "FAIL: path traversal guard failed\n");
        fl_mc_shutdown();
        return 1;
    }
    if (!fl_sbc_fs_resolve(&fs_ctx, "/data/projects/init.f11", 23, resolved, sizeof resolved)) {
        fprintf(stderr, "FAIL: valid fs1 path rejected\n");
        fl_mc_shutdown();
        return 1;
    }

    surf = (fl_sbc_surface_t *)calloc(1u, sizeof *surf);
    if (!surf) {
        fl_mc_shutdown();
        return 1;
    }
    memset(&panel, 0, sizeof panel);
    panel.lcd[0] = 0xF800u;
    panel.lcd_writes = 7u;
    memset(&fb, 0, sizeof fb);
    fl_sbc_surface_sync(surf, &fb, &panel);
    if (surf->width != FM1P_LCD_W || surf->rgb565_be[0] != 0xF800u || surf->writes != 7u) {
        fprintf(stderr, "FAIL: surface fallback sync mismatch\n");
        free(surf);
        fl_mc_shutdown();
        return 1;
    }
    free(surf);

    fl_adpf_report_ns(500000, 128u);
    fl_mc_get_telemetry(&telem);
    printf("[self-test] jobs_submitted=%llu jobs_completed=%llu wait_calls=%llu fs_root=%s\n",
           (unsigned long long)telem.jobs_submitted,
           (unsigned long long)telem.jobs_completed,
           (unsigned long long)telem.wait_calls,
           fs_ctx.root);

    fl_mc_shutdown();
    if (MC_WORKERS() != 0u) {
        fprintf(stderr, "FAIL: MC_WORKERS != 0 after shutdown\n");
        return 1;
    }
    printf("[self-test] PASS\n");
    return 0;
}

int main(int argc, char **argv)
{
    const char *core_path = NULL;
    uint32_t blocks = 16u;
    int i;

    for (i = 1; i < argc; i++) {
        if (strcmp(argv[i], "--self-test") == 0)
            return fl_sbc_self_test();
        if (strcmp(argv[i], "--core") == 0 && i + 1 < argc)
            core_path = argv[++i];
        else if (strcmp(argv[i], "--blocks") == 0 && i + 1 < argc)
            blocks = (uint32_t)atoi(argv[++i]);
    }

    if (!core_path) {
        printf("Usage: %s --self-test | --core <frankenlucca.fm1core> [--blocks N]\n", argv[0]);
        return fl_sbc_self_test();
    }

    {
        fl_sbc_module_t mod;
        fl_sbc_fs_ctx_t fs_ctx;
        fl_sbc_surface_t *surf;
        float audio_f32[FM1P_BLOCK * 2u];
        uint32_t b, ms = 0u;

        fl_mc_init();
        if (!fl_sbc_open_core(core_path, &mod)) {
            fprintf(stderr, "Failed to load ABI %u core: %s\n", FM1CORE_ABI, core_path);
            fl_mc_shutdown();
            return 1;
        }
        memset(&fs_ctx, 0, sizeof fs_ctx);
        fl_sbc_xdg_root(fs_ctx.root, sizeof fs_ctx.root);
        (void)fl_mkdir_p(fs_ctx.root);
        {
            fm1core_set_fs_host_fn set_fs = NULL;
#if !defined(_WIN32)
            set_fs = (fm1core_set_fs_host_fn)dlsym(mod.dl, "fm1core_set_fs_host");
#else
            set_fs = (fm1core_set_fs_host_fn)(void *)GetProcAddress((HMODULE)mod.dl, "fm1core_set_fs_host");
#endif
            if (set_fs)
                set_fs(&fs_ctx, fl_sbc_fs_request, fl_sbc_fs_poll,
                       fl_sbc_fs_cancel, fl_sbc_fs_changed, fl_sbc_fs_apply);
        }

        mod.core->panel->ready = 2u;
        mod.core->options(NULL, 1, 0, 1);
        mod.core->init(0);
        (void)fl_sbc_midi_in(mod.core, 0x90u, 60u, 100u);

        surf = (fl_sbc_surface_t *)calloc(1u, sizeof *surf);
        for (b = 0u; b < blocks; b++) {
            uint32_t t;
            for (t = 0u; t < 3u; t++) {
                mod.core->tick(ms++);
                if ((ms % 15u) == 0u)
                    mod.core->frame();
                else
                    mod.core->idle();
            }
            fl_sbc_pull_audio_f32(mod.core, audio_f32, FM1P_BLOCK);
            if (mod.fb_fn)
                fl_sbc_surface_sync(surf, mod.fb_fn(), mod.core->panel);
        }
        printf("[sbc] booted %s %s (%ux%u, writes=%u)\n",
               mod.core->name, mod.core->version,
               surf ? surf->width : 0u, surf ? surf->height : 0u,
               surf ? surf->writes : 0u);
        free(surf);
        mod.core->shutdown();
        fl_sbc_close_core(&mod);
        fl_mc_shutdown();
    }
    return 0;
}
