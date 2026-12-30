/* SPDX-License-Identifier: MPL-2.0 OR GPL-3.0-only */
/* FL-Provenance: ORIGINAL_SOLO_AUTHORED */
/* Explicit portable C11 Hardware Abstraction Layer (HAL) contract for
 * FrankenLucca Unleashed hosts:
 *   - Android arm64-v8a (RemoteFM1Android / RFMEngine.cpp)
 *   - Linux ARM64 SBC (Raspberry Pi 5 Cortex-A76, RK3588: ALSA/PipeWire + DRM/KMS)
 *   - Native Desktop DAW (VST3 / CLAP / LV2)
 *   - WebAssembly /demo/ (AudioWorklet + Canvas)
 *
 * Strictly free of Android, JNI, Windows, or UI framework headers. */

#ifndef FL_HAL_H
#define FL_HAL_H

#include "fl_mc_posix.h"

#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define FL_HAL_ABI_VERSION  1u
#define FL_HAL_DISP_W       800u
#define FL_HAL_DISP_H       600u
#define FL_HAL_DEFAULT_SR   44100u
#define FL_HAL_DEFAULT_BLK  128u

/* ----------------------------------------------------------- Audio HAL --- */
typedef void (*fl_hal_audio_cb_t)(float *stereo_interleaved, uint32_t frames, void *user);

typedef struct {
    uint32_t sample_rate;
    uint32_t block_frames;
    uint32_t channels;        /* 2 = stereo interleaved float32 */
    uint32_t realtime_prio;   /* 1 = request SCHED_FIFO / MMCSS / AAudio RT */
} fl_hal_audio_cfg_t;

typedef struct {
    int  (*open)(void *ctx, const fl_hal_audio_cfg_t *cfg, fl_hal_audio_cb_t cb, void *user);
    void (*start)(void *ctx);
    void (*stop)(void *ctx);
    void (*close)(void *ctx);
    uint32_t (*xruns)(void *ctx);
} fl_hal_audio_t;

/* ------------------------------------------------------------ MIDI HAL --- */
typedef struct {
    int (*read_pkt)(void *ctx, uint32_t *pkt_out);   /* 1 if 3-byte MIDI pkt dequeued */
    int (*write_pkt)(void *ctx, uint32_t pkt);       /* 1 if sent */
} fl_hal_midi_io_t;

/* --------------------------------------------------------- Display HAL --- */
typedef struct {
    uint16_t width;           /* default 800 */
    uint16_t height;          /* default 600 */
    uint16_t stride_px;
    uint16_t flags;
    void (*present_rgb565)(void *ctx, const uint16_t *fb_rgb565,
                           uint16_t w, uint16_t h, uint16_t stride_px);
} fl_hal_display_t;

/* --------------------------------------------------------- Storage HAL --- */
typedef struct {
    const char *root_dir;     /* e.g. ~/.local/share/frankenlucca or SAF mirror */
    int32_t (*request)(int32_t op, const char *path, int32_t flags,
                       int64_t offset, void *buf, int32_t len, void *ctx);
    int32_t (*poll)(int32_t req_id, void *ctx);
    void    (*cancel)(int32_t req_id, void *ctx);
} fl_hal_storage_t;

/* --------------------------------------------------------- Threads HAL --- */
typedef struct {
    uint32_t (*worker_count)(void);
    int      (*submit)(void (*fn)(uintptr_t), uintptr_t arg);
    void     (*wait_all)(void);
    void     (*telemetry)(fl_mc_telemetry_t *out);
} fl_hal_threads_t;

/* -------------------------------------------------------- Aggregate Host --- */
typedef struct {
    uint32_t         abi_version;
    const char      *host_name;     /* e.g. "android-ndk", "linux-arm64-sbc", "daw" */
    void            *ctx;
    fl_hal_audio_t   audio;
    fl_hal_midi_io_t midi;
    fl_hal_display_t display;
    fl_hal_storage_t storage;
    fl_hal_threads_t threads;
} fl_hal_host_t;

/* Populate default thread callbacks backed by fl_mc_posix. */
static inline void fl_hal_bind_mc_threads(fl_hal_host_t *host)
{
    if (!host) {
        return;
    }
    host->abi_version = FL_HAL_ABI_VERSION;
    host->threads.worker_count = fl_mc_workers;
    host->threads.submit = fl_mc_submit;
    host->threads.wait_all = fl_mc_wait_all;
    host->threads.telemetry = fl_mc_get_telemetry;
}

#ifdef __cplusplus
}
#endif

#endif /* FL_HAL_H */
