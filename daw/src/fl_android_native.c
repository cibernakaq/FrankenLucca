/* SPDX-License-Identifier: GPL-3.0-only */
/* Native ARM64 ABI 6 fm1core for FrankenLucca Unleashed (RemoteFM1Android).
 * Compiles Felucca Unleashed's browser/emulator unit (web/emu/felucca_web.c) on top
 * of FM1VST's felucca_web family glue (fw_core.h) and Tier 2 parameter map
 * (core_felucca_params.c), adding:
 *   - Persistent lock-free/futex multi-core worker pool (up to 6 workers, NATIVE MC)
 *   - ARM64 Big/Prime cluster sched_setaffinity pinning via sysfs cpuinfo_max_freq
 *   - Optional Android APerformanceHintSession (ADPF) reporting for coordinator + workers
 *   - 64-bit pointer-safe fb1 (up to 800x600 RGB565 BE) & touch1 exports
 *   - Stereo audio input push (fm1core_audio_in)
 *   - Native fs1 host dispatch hooks (fm1core_set_fs_host / fl_native_fs_*) */

#ifndef _GNU_SOURCE
#define _GNU_SOURCE
#endif
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#include "../../firmware/src/generated/about_meta.h"

#ifndef FM1CORE_ID
#define FM1CORE_ID "frankenlucca"
#endif
#ifndef FM1CORE_NAME
#define FM1CORE_NAME "FrankenLucca Unleashed"
#endif
#ifndef FM1CORE_VERSION
#define FM1CORE_VERSION FL_ABOUT_VERSION_NUM
#endif
#ifndef FELUCCA_VERSION
#define FELUCCA_VERSION FL_ABOUT_VERSION_TAG
#endif
#ifndef FM1CORE_FAMILY
#define FM1CORE_FAMILY "felucca_web"
#endif
#ifndef FM1CORE_LICENSE
#define FM1CORE_LICENSE FL_ABOUT_LICENSE
#endif
#ifndef FM1CORE_CREDITS
#define FM1CORE_CREDITS FL_ABOUT_FIRMWARE_CREDITS
#endif
#ifndef FELUCCA_ID
#define FELUCCA_ID "FM-1_918"
#endif
#ifndef FELUCCA_UNLEASHED
#define FELUCCA_UNLEASHED 1
#endif
#ifndef FELUCCA_ADPCM
#define FELUCCA_ADPCM 1
#endif
#ifndef FELUCCA_SLICE
#define FELUCCA_SLICE 1
#endif
#ifndef FM1CORE_RFM1
#define FM1CORE_RFM1 1
#endif
#ifndef FELUCCA_CPU2
#define FELUCCA_CPU2 1
#endif
#ifndef FM1CORE_NATIVE_FS1
#define FM1CORE_NATIVE_FS1 1
#endif

/* --------------------------------- Reusable POSIX/Android Multi-Core Pool --- */
#include "../../platform/fl_mc_posix.c"

/* ---------------------------------------------- fs1 native host hooks --- */
typedef int32_t (*fm1_fs_req_fn)(int32_t op, const char *path, int32_t path_len, int64_t offset, void *buf, int32_t len, void *ctx);
typedef int32_t (*fm1_fs_poll_fn)(int32_t id, void *ctx);
typedef void (*fm1_fs_cancel_fn)(int32_t id, void *ctx);
typedef int32_t (*fm1_fs_changed_fn)(void *ctx);
typedef void (*fm1_fs_apply_fn)(void *ctx);

static void *fl_fs_ctx;
static fm1_fs_req_fn fl_fs_req;
static fm1_fs_poll_fn fl_fs_poll;
static fm1_fs_cancel_fn fl_fs_cancel;
static fm1_fs_changed_fn fl_fs_changed;
static fm1_fs_apply_fn fl_fs_apply;

int32_t fl_native_fs_request(int32_t op, const char *path, int32_t path_len, int64_t offset, void *buf, int32_t len)
{
    return fl_fs_req ? fl_fs_req(op, path, path_len, offset, buf, len, fl_fs_ctx) : -8;
}

int32_t fl_native_fs_poll(int32_t id)
{
    return fl_fs_poll ? fl_fs_poll(id, fl_fs_ctx) : -8;
}

void fl_native_fs_cancel(int32_t id)
{
    if (fl_fs_cancel)
        fl_fs_cancel(id, fl_fs_ctx);
}

int32_t fl_native_fs_changed(void)
{
    return fl_fs_changed ? fl_fs_changed(fl_fs_ctx) : 0;
}

static void fl_fs_apply_now(void)
{
    if (fl_fs_apply)
        fl_fs_apply(fl_fs_ctx);
}

/* --------------------------------------------------- felucca_web unit --- */
#define FM1CORE_FW_P fe
#define FM1CORE_FW_WEB_C "web/emu/felucca_web.c"
#define FM1CORE_FW_ANIM_IDLE 1
#define FM1CORE_FW_EDITOR_C "firmware/src/editor.c"
#define FM1CORE_FW_OTA_C "firmware/bsp/chip/ota.c"
#define FM1CORE_FW_HOST_FRAMES 1
#define FM1CORE_FW_KB_VEL 1

static int felucca_unleashed_sx_accept(const uint8_t *f, uint32_t n);
static void felucca_unleashed_lcd_out(void);
#define FM1CORE_FW_BEFORE_BOOT() (fm1core_fw_sxi.accept = felucca_unleashed_sx_accept)
#define FM1CORE_FW_LCD_OUT(p) ((void)(p), felucca_unleashed_lcd_out())

#include "fw_core.h"
#if FELUCCA_UNLEASHED
#include "../../firmware/src/unleashed/mi/mi_fx.h"
#include "../../firmware/src/unleashed/mi/mi_synth.h"
#include "../../firmware/src/unleashed/ul_stress_bench.c"
#endif

/* ---------------------------------------- fb1 / touch1 / audio_in / fs1 --- */
#define FL_FB1_MAGIC   0x31424652u
#define FL_FB1_VERSION 1u
#define FL_FB1_MAX_W   800u
#define FL_FB1_MAX_H   600u

typedef struct {
    uint32_t magic;    /* 0x31424652u ('RFB1') */
    uint32_t version;  /* 1u */
    uint16_t max_w, max_h, width, height, stride, pad;
    uint32_t writes, flags;
    const uint16_t *px;
} fm1core_fb_info_t;

static fm1core_fb_info_t fl_fb_info;

static void fl_fb1_sync(void)
{
    fl_fb_info.magic   = FL_FB1_MAGIC;
    fl_fb_info.version = FL_FB1_VERSION;
    fl_fb_info.max_w   = FL_FB1_MAX_W;
    fl_fb_info.max_h   = FL_FB1_MAX_H;
    fl_fb_info.width   = (uint16_t)web_fb_w;
    fl_fb_info.height  = (uint16_t)web_fb_h;
    fl_fb_info.stride  = (uint16_t)web_fb_w;
    fl_fb_info.pad     = 0u;
    fl_fb_info.writes  = web_draws;
    fl_fb_info.flags   = (web_fb_w > 240u || web_fb_h > 240u) ? 1u : 0u;
    fl_fb_info.px      = web_fb;
}

static void felucca_unleashed_lcd_out(void)
{
    fm1panel_t *p = FM1CORE_PANEL;
    fl_fb1_sync();
    if (web_draws == p->lcd_writes)
        return;
    if (web_fb_w == FM1P_LCD_W && web_fb_h == FM1P_LCD_H) {
        fm1p_lcd_out(p, web_fb, web_draws);
        return;
    }
    {
        const uint32_t cw = web_fb_w < FM1P_LCD_W ? web_fb_w : FM1P_LCD_W;
        const uint32_t ch = web_fb_h < FM1P_LCD_H ? web_fb_h : FM1P_LCD_H;
        uint32_t y;
        for (y = 0; y < ch; y++) {
            memcpy(&p->lcd[y * FM1P_LCD_W], &web_fb[y * web_fb_w], cw * sizeof(uint16_t));
            if (cw < FM1P_LCD_W)
                memset(&p->lcd[y * FM1P_LCD_W + cw], 0, (FM1P_LCD_W - cw) * sizeof(uint16_t));
        }
        if (ch < FM1P_LCD_H)
            memset(&p->lcd[ch * FM1P_LCD_W], 0, (FM1P_LCD_H - ch) * FM1P_LCD_W * sizeof(uint16_t));
    }
    p->lcd_writes = web_draws;
}

FM1CORE_EXPORT const fm1core_fb_info_t *fm1core_fb(void)
{
    ul_fb1_host = 1u;
    fl_fb1_sync();
    return &fl_fb_info;
}

FM1CORE_EXPORT int32_t fm1core_fb_resize(int32_t w, int32_t h)
{
    int32_t rc;
    ul_fb1_host = 1u;
    if (w < (int32_t)FM1P_LCD_W || w > (int32_t)FL_FB1_MAX_W ||
        h < (int32_t)FM1P_LCD_H || h > (int32_t)FL_FB1_MAX_H)
        return 0;
    rc = ul_fb_resize(w, h);
    if (rc) {
        fl_fb1_sync();
        if (web_booted && !web_boot_ms)
            ui_draw();
        fm1core_fw_out();
    }
    return rc;
}

FM1CORE_EXPORT int32_t fm1core_touch(int32_t kind, int32_t x, int32_t y, int32_t pointer_id)
{
    int32_t handled;
    if (!web_booted || web_boot_ms)
        return 0;
    handled = ul_touch_event(kind, x, y, pointer_id);
    if (handled) {
        ui_draw();
        fm1core_fw_out();
    }
    return handled;
}

FM1CORE_EXPORT void fm1core_audio_in(const int16_t *stereo, uint32_t frames)
{
#if FELUCCA_UNLEASHED && !defined(__PI32V2__)
    ul_ain_push_stereo_s16_f32sync(stereo, frames);
#else
    ul_ain_push_stereo(stereo, frames);
#endif
}

FM1CORE_EXPORT void fm1core_audio_in_f32(const float *stereo, uint32_t frames)
{
#if FELUCCA_UNLEASHED && !defined(__PI32V2__)
    ul_ain_push_stereo_f32(stereo, frames);
#else
    (void)stereo;
    (void)frames;
#endif
}

FM1CORE_EXPORT void fm1core_set_fs_host(void *ctx, fm1_fs_req_fn req, fm1_fs_poll_fn poll,
                                        fm1_fs_cancel_fn cancel, fm1_fs_changed_fn changed,
                                        fm1_fs_apply_fn apply)
{
    fl_fs_ctx = ctx;
    fl_fs_req = req;
    fl_fs_poll = poll;
    fl_fs_cancel = cancel;
    fl_fs_changed = changed;
    fl_fs_apply = apply;
}

/* Accept raw Sequential Prophet-5 Rev 4 SysEx (F0 01 31/32 02/03/06 ... F7),
 * Sequential Prophet-600 (F0 01 02 ... F7), GliGli P600 (F0 00 61 16 01 ... F7),
 * and Guru-600 frames (F0 7D 47 36 ... F7) in addition to Felucca editor (7D 46 4C). */
static int felucca_unleashed_sx_accept(const uint8_t *f, uint32_t n)
{
    if (n >= 3u && f[0] == 1u && (f[1] == 0x31u || f[1] == 0x32u) &&
        (f[2] == 2u || f[2] == 3u || f[2] == 6u))
        return 1;
    if (n >= 3u && f[0] == 0x01u && f[1] == 0x02u)
        return 1;
    if (n >= 5u && f[0] == 0x00u && f[1] == 0x61u && f[2] == 0x16u && f[3] == 0x01u)
        return 1;
    if (n >= 4u && f[0] == 0x7Du && f[1] == 0x47u && f[2] == 0x36u)
        return 1;
    return fm1core_fw_sx_accept(f, n);
}

/* Tier 2 parameter map and live knob targets (reaches the firmware's statics). */
#include "core_felucca_params.c"

/* ------------------------------------------- lifecycle / fs1 wrappers --- */
static void fl_native_init(int demo)
{
    fl_mc_init();
    fl_adpf_init(128u);
    fm1core_fe_init(demo);
#if FELUCCA_UNLEASHED
    mi_w3_bind_fx(&ul_w3_hooks);
    mi_w3_bind_synth(&ul_w3_hooks);
    mi_v220_bind_neural(&ul_v220_neural_hooks);
    ul_lufs_init(&ul_lufs_master, FS);
#endif
    fm1core_atexit(fl_mc_shutdown);
}

static void fl_native_tick(uint32_t ms)
{
    fl_fs_apply_now();
    fm1core_fe_tick(ms);
}

static void fl_native_frame(void)
{
    fl_fs_apply_now();
    fm1core_fe_frame();
}

static void fl_native_idle(void)
{
    fl_fs_apply_now();
    fm1core_fe_idle();
}

static void fl_native_audio(int16_t *stereo, uint32_t frames)
{
    struct timespec t0, t1;
    clock_gettime(CLOCK_MONOTONIC, &t0);
    fl_fs_apply_now();
    fm1core_fe_audio(stereo, frames);
    clock_gettime(CLOCK_MONOTONIC, &t1);
    int64_t elapsed_ns = ((int64_t)(t1.tv_sec - t0.tv_sec) * 1000000000LL) + (int64_t)(t1.tv_nsec - t0.tv_nsec);
    fl_adpf_report_ns(elapsed_ns, frames);
}

FM1CORE_EXPORT void fm1core_audio_f32(float *stereo, uint32_t frames)
{
    struct timespec t0, t1;
    uint32_t k;
    const float scale = (float)(8388608.0 / (32768.0 * (double)(1u << OUT_SHIFT)));
    if (!stereo || frames == 0u)
        return;
    if (fm1core_halted() || !fm1core_fw_ready) {
        memset(stereo, 0, (size_t)frames * 2u * sizeof *stereo);
        return;
    }
    clock_gettime(CLOCK_MONOTONIC, &t0);
    fl_fs_apply_now();
    for (k = 0u; k < frames; k++) {
        if (ring_r == ring_w) {
            stereo[2u * k] = 0.0f;
            stereo[2u * k + 1u] = 0.0f;
            continue;
        }
        {
            const uint32_t idx = (ring_r++ % RING) * 2u;
            float l = ring[idx] * scale;
            float r = ring[idx + 1u] * scale;
            if (l > 1.0f)
                l = 1.0f;
            else if (l < -1.0f)
                l = -1.0f;
            if (r > 1.0f)
                r = 1.0f;
            else if (r < -1.0f)
                r = -1.0f;
            stereo[2u * k] = l;
            stereo[2u * k + 1u] = r;
        }
    }
    clock_gettime(CLOCK_MONOTONIC, &t1);
    {
        int64_t elapsed_ns = ((int64_t)(t1.tv_sec - t0.tv_sec) * 1000000000LL) + (int64_t)(t1.tv_nsec - t0.tv_nsec);
        fl_adpf_report_ns(elapsed_ns, frames);
    }
}

static void fl_native_shutdown(void)
{
    fm1core_fe_shutdown();
    fl_mc_shutdown();
}

/* --------------------------------- Multi-core & ADPF runtime telemetry --- */
FM1CORE_EXPORT int32_t fm1core_mc_workers(void)
{
    return (int32_t)fl_mc_workers();
}

FM1CORE_EXPORT int32_t fm1core_mc_cores(void)
{
    return fl_mc_cores();
}

FM1CORE_EXPORT int32_t fm1core_mc_big_cores(void)
{
    return fl_mc_big_cores();
}

FM1CORE_EXPORT int32_t fm1core_mc_big_pinned(void)
{
    return fl_mc_big_pinned();
}

FM1CORE_EXPORT int32_t fm1core_mc_adpf_active(void)
{
    return fl_mc_adpf_active();
}

FM1CORE_EXPORT int32_t fl_stress_bench_run(int32_t tier, char *json_out, int32_t max_len)
{
#if FELUCCA_UNLEASHED
    return ul_stress_bench_run_json(tier, json_out, max_len);
#else
    if (json_out && max_len > 0)
        snprintf(json_out, (size_t)max_len, "{\"error\":\"unleashed core required\"}");
    return 0;
#endif
}

FM1CORE_EXPORT int32_t rfm1_stress_bench_run(int32_t tier, char *json_out, int32_t max_len)
{
    return fl_stress_bench_run(tier, json_out, max_len);
}

FM1CORE_EXPORT int32_t fl_rave_inject_latent(uint32_t track_idx, const float *latent16, uint32_t dim)
{
#if FELUCCA_UNLEASHED
    ul_rave_inject_latent(track_idx, latent16, dim);
    return 0;
#else
    (void)track_idx;
    (void)latent16;
    (void)dim;
    return -1;
#endif
}

FM1CORE_EXPORT int32_t fl_rave_inject_spectral64(uint32_t track_idx, const float *h64, const float *n16, float disp)
{
#if FELUCCA_UNLEASHED
    ul_rave_inject_spectral64(track_idx, h64, n16, disp);
    return 0;
#else
    (void)track_idx; (void)h64; (void)n16; (void)disp;
    return -1;
#endif
}

FM1CORE_EXPORT int32_t fl_nwdf_inject_profile(uint32_t track_idx, const float *p6, uint32_t dim)
{
#if FELUCCA_UNLEASHED
    ul_nwdf_inject_profile(track_idx, p6, dim);
    return 0;
#else
    (void)track_idx; (void)p6; (void)dim;
    return -1;
#endif
}

/* GENO-DNA Host Bridge: cmd 0=seed, 1=set_parent(a=slot), 2=breed(a=mut%,b=rng),
 * 3=audition(a=branch,b=morph_q10), 4=star(a=branch), 5=locks(a=mask), 6=undo, 7=commit */
FM1CORE_EXPORT int32_t fl_geno_cmd(uint32_t track_idx, uint32_t cmd, int32_t arg_a, int32_t arg_b)
{
#if FELUCCA_UNLEASHED
    uint32_t ti = track_idx % NTRK;
    switch (cmd) {
    case 0u: ul_geno_seed_from_track(ti); return 0;
    case 1u: ul_geno_set_parent(ti, (uint32_t)(arg_a != 0)); return 0;
    case 2u: ul_geno_breed(ti, (uint32_t)clamp(arg_a, 0, 100), (uint32_t)arg_b); return (int32_t)ul_geno_col[ti].generation;
    case 3u: ul_geno_audition_branch(ti, (uint32_t)arg_a, (float)clamp(arg_b, 0, 1000) * 0.001f); return 0;
    case 4u: ul_geno_toggle_star(ti, (uint32_t)arg_a); return (int32_t)ul_geno_col[ti].branch[(uint32_t)arg_a % UL_GENO_BRANCHES].starred;
    case 5u: ul_geno_set_locks(ti, (uint8_t)arg_a); return (int32_t)ul_geno_col[ti].lock_mask;
    case 6u: return ul_geno_undo(ti);
    case 7u: ul_geno_commit(ti); return 0;
    default: return -1;
    }
#else
    (void)track_idx; (void)cmd; (void)arg_a; (void)arg_b;
    return -1;
#endif
}

/* Telemetry: packs 12 ints: [gen, lock_mask, active_branch, undo_count, fit0..fit7 (0..1000), stars_bits in upper byte of [3]] */
FM1CORE_EXPORT int32_t fl_geno_status(uint32_t track_idx, int32_t *out12)
{
#if FELUCCA_UNLEASHED
    uint32_t ti = track_idx % NTRK, b, stars = 0u;
    const ul_geno_colony_t *c = &ul_geno_col[ti];
    if (!out12) return -1;
    for (b = 0u; b < UL_GENO_BRANCHES; b++) {
        if (c->branch[b].starred) stars |= (1u << b);
        out12[4u + b] = (int32_t)c->branch[b].fitness_q10;
    }
    out12[0] = (int32_t)c->generation;
    out12[1] = (int32_t)c->lock_mask;
    out12[2] = (int32_t)c->active_branch;
    out12[3] = (int32_t)(c->undo_count | (stars << 8) | (c->has_parents ? (1u << 16) : 0u));
    return c->inited ? 1 : 0;
#else
    (void)track_idx; (void)out12;
    return 0;
#endif
}

FM1CORE_EXPORT int32_t fl_geno_match_wav_load(uint32_t track_idx, const float *pcm, uint32_t n_smp, uint32_t sr)
{
#if FELUCCA_UNLEASHED
    return ul_geno_set_target_pcm(track_idx, pcm, n_smp, sr);
#else
    (void)track_idx; (void)pcm; (void)n_smp; (void)sr;
    return 0;
#endif
}

FM1CORE_EXPORT int32_t fl_geno_match_wav_step(uint32_t track_idx, float mut01)
{
#if FELUCCA_UNLEASHED
    return (int32_t)ul_geno_match_step_live(track_idx, mut01);
#else
    (void)track_idx; (void)mut01;
    return 0;
#endif
}

FM1CORE_EXPORT int32_t fl_dsl_eval_patch(uint32_t track_idx, const char *src, char *err_buf, uint32_t err_cap)
{
#if FELUCCA_UNLEASHED
    ul_patch_dsl_res_t r = ul_patch_dsl_eval(track_idx, src);
    if (err_buf && err_cap > 0u) {
        uint32_t k = 0u;
        while (r.error[k] && k + 1u < err_cap) { err_buf[k] = r.error[k]; k++; }
        err_buf[k] = '\0';
    }
    return r.ok ? (int32_t)r.applied : -((int32_t)(r.line > 0u ? r.line : 1u));
#else
    (void)track_idx; (void)src; (void)err_buf; (void)err_cap;
    return -1;
#endif
}

FM1CORE_EXPORT int32_t fl_dsl_compile_synth(uint32_t track_idx, const char *src, char *err_buf, uint32_t err_cap)
{
#if FELUCCA_UNLEASHED
    uint32_t ti = track_idx % NTRK;
    ul_sdsl_res_t r = ul_sdsl_compile(ti, src);
    if (err_buf && err_cap > 0u) {
        uint32_t k = 0u;
        while (r.error[k] && k + 1u < err_cap) { err_buf[k] = r.error[k]; k++; }
        err_buf[k] = '\0';
    }
    if (r.ok) {
        trk[ti].engine = ENGI_USERDSP;
        trk[ti].eng_req = ENGI_USERDSP;
        trk[ti].p[P_E0] = (int16_t)UDSP_SCRIPT;
    }
    return r.ok ? (int32_t)r.n_ops : -((int32_t)(r.line > 0u ? r.line : 1u));
#else
    (void)track_idx; (void)src; (void)err_buf; (void)err_cap;
    return -1;
#endif
}

/* v5.31 #96 MORPHO-RD Impact & A<->B Oscillating Trajectory */
FM1CORE_EXPORT int32_t fl_morpho_rd_set(uint32_t track_idx, uint32_t impact, uint32_t traj, uint32_t manual_pos)
{
#if FELUCCA_UNLEASHED
    uint32_t ti = track_idx % NTRK;
    ul_mrd_ensure_init(ti);
    ul_mrd_cfg[ti].impact = (uint8_t)clamp((int32_t)impact, 0, 127);
    ul_mrd_cfg[ti].traj = (uint8_t)(traj & 3u);
    ul_mrd_cfg[ti].manual_pos = (uint8_t)clamp((int32_t)manual_pos, 0, 127);
    return 0;
#else
    (void)track_idx; (void)impact; (void)traj; (void)manual_pos;
    return -1;
#endif
}

/* v5.31 CROSS-MORPH (Same & Cross-Engine Track A <-> Track B) */
FM1CORE_EXPORT int32_t fl_xmorph_set(uint32_t en, uint32_t ta, uint32_t tb, uint32_t mode,
                                     uint32_t traj, uint32_t mirror, uint32_t pos,
                                     uint32_t rate, uint32_t depth)
{
#if FELUCCA_UNLEASHED
    uint32_t tb_c = tb % NTRK;
    ul_xmorph_configure((uint8_t)en, (uint8_t)ta, (uint8_t)tb_c, (uint8_t)mode,
                        (uint8_t)traj, (uint8_t)mirror, (uint8_t)pos,
                        (uint8_t)rate, (uint8_t)depth);
    if (en && part_off(tb_c))
        parts_set_off(tb_c, 0);
    return 0;
#else
    (void)en; (void)ta; (void)tb; (void)mode; (void)traj; (void)mirror; (void)pos; (void)rate; (void)depth;
    return -1;
#endif
}

FM1CORE_EXPORT int32_t fl_xmorph_status(int32_t *out10)
{
#if FELUCCA_UNLEASHED
    if (!out10) return -1;
    out10[0] = (int32_t)ul_xmorph.enabled;
    out10[1] = (int32_t)ul_xmorph.trk_a;
    out10[2] = (int32_t)ul_xmorph.trk_b;
    out10[3] = (int32_t)ul_xmorph.mode;
    out10[4] = (int32_t)ul_xmorph.traj;
    out10[5] = (int32_t)ul_xmorph.midi_mirror;
    out10[6] = (int32_t)(ul_xmorph.cur_pos * 127.0f + 0.5f);
    out10[7] = (int32_t)ul_xmorph.rate_u8;
    out10[8] = (int32_t)ul_xmorph.depth_u8;
    out10[9] = (int32_t)ul_xmorph.pos_u8;
    return ul_xmorph.enabled ? 1 : 0;
#else
    (void)out10;
    return 0;
#endif
}

/* v5.31 Guitar & String Articulations (10 techniques + pick position + triple-way flags) */
FM1CORE_EXPORT int32_t fl_sartic_set(uint32_t track_idx, uint32_t tech, uint32_t pick_pos,
                                     uint32_t depth, uint32_t flags)
{
#if FELUCCA_UNLEASHED
    ul_sartic_set_cfg(track_idx, (uint8_t)tech, (uint8_t)pick_pos, (uint8_t)depth, (uint8_t)flags);
    return 0;
#else
    (void)track_idx; (void)tech; (void)pick_pos; (void)depth; (void)flags;
    return -1;
#endif
}

FM1CORE_EXPORT int32_t fl_sartic_trigger(uint32_t track_idx, uint32_t tech)
{
#if FELUCCA_UNLEASHED
    ul_sartic_trigger(track_idx, (uint8_t)tech);
    return 0;
#else
    (void)track_idx; (void)tech;
    return -1;
#endif
}

FM1CORE_EXPORT void fl_rt_telem_read(float *out48)
{
#if FELUCCA_UNLEASHED
    ul_rt_telem_read_f32(out48);
#else
    if (out48) {
        uint32_t i;
        for (i = 0u; i < 48u; i++) out48[i] = 0.0f;
    }
#endif
}

FM1CORE_EXPORT void fl_rt_notes_read(uint32_t *out9)
{
#if FELUCCA_UNLEASHED
    ul_rt_notes_read_u32(out9);
#else
    if (out9) {
        uint32_t i;
        for (i = 0u; i < 9u; i++) out9[i] = 0u;
    }
#endif
}

/* ------------------------------------------------ ABI 6 descriptor --- */
static fm1core_t FRANKENLUCCA_CORE = {
    .abi_version = FM1CORE_ABI,
    .id = FM1CORE_ID,
    .name = FM1CORE_NAME,
    .version = FM1CORE_VERSION,
    .source_url = FL_ABOUT_REPO_URL,
    .family = FM1CORE_FAMILY,
    .license = FM1CORE_LICENSE,
    .gated = NULL,
    .flash_size = 0x100000u,
    .button_names = {"FX", "SEL", "ENV", "LFO", "EDIT", "GLO", "HOME", "SAVE", "ARP", "SEQ", "PLAY", "REC",
                     "OCT-", "OCT+"},
    .params = NULL,
    .nparams = 0,
    .panel = &fm1core_fe_panel,
    .keymap = NULL,
    .options = fm1core_fe_options,
    .boot_options = fm1core_fe_boot_options,
    .init = fl_native_init,
    .tick = fl_native_tick,
    .frame = fl_native_frame,
    .idle = fl_native_idle,
    .audio = fl_native_audio,
    .midi_in = fm1core_fe_midi_in,
    .midi_out_take = fm1core_fe_midi_out_take,
    .dump = fm1core_fe_dump,
    .stats = fm1core_fe_stats,
    .ui_info = fm1core_fe_ui_info,
    .shutdown = fl_native_shutdown,
    .halted = fm1core_fe_halted,
    .flash_stage = fm1core_fe_flash_stage,
    .flash = fm1core_fe_flash,
    .flash_dirty = fm1core_fe_flash_dirty,
    .flash_sync = fm1core_fe_flash_sync,
    .param_epoch = fm1core_fe_param_epoch,
    .knob_target = fm1core_fe_knob_target,
    .credits = FM1CORE_CREDITS,
};

FM1CORE_EXPORT const fm1core_t *fm1core_get(uint32_t abi_version)
{
    if (abi_version != FM1CORE_ABI)
        return NULL;
    if (!FRANKENLUCCA_CORE.keymap)
        FRANKENLUCCA_CORE.keymap = fm1core_fe_keymap();
    if (!FRANKENLUCCA_CORE.params)
        FRANKENLUCCA_CORE.params = fm1core_fe_params(&FRANKENLUCCA_CORE.nparams);
    return &FRANKENLUCCA_CORE;
}
