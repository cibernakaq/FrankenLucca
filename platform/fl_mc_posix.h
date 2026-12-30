/* SPDX-License-Identifier: MPL-2.0 OR GPL-3.0-only */
/* FL-Provenance: ORIGINAL_SOLO_AUTHORED */
/* Reusable POSIX / Linux ARM64 / Android / Win32 multi-core worker pool
 * extracted from daw/src/fl_android_native.c for FrankenLucca Unleashed.
 *
 * Targets:
 *   - Android arm64-v8a (__ANDROID__): pthread + Linux futex + sysfs
 *     cpuinfo_max_freq Big/Prime affinity + optional ADPF (libandroid.so).
 *   - Linux ARM64 / x86_64 SBCs (__linux__, e.g., Raspberry Pi 5 Cortex-A76,
 *     RK3588): pthread + Linux futex + sysfs cpuinfo_max_freq affinity.
 *   - Generic POSIX (!__linux__ && !_WIN32): pthread + condvar worker pool.
 *   - Windows (_WIN32): Win32 threads + CONDITION_VARIABLE worker pool. */

#ifndef FL_MC_POSIX_H
#define FL_MC_POSIX_H

#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define FL_MC_MAX_WORKERS 6u
#define FL_MC_MAX_CPUS    64u

typedef struct {
    uint32_t online;
    uint32_t workers;
    int32_t  cores;
    int32_t  big_cores;
    int32_t  big_pinned;
    int32_t  adpf_active;
    uint64_t jobs_submitted;
    uint64_t jobs_completed;
    uint64_t wait_calls;
} fl_mc_telemetry_t;

/* Lifecycle & job dispatch */
void     fl_mc_init(void);
void     fl_mc_shutdown(void);
uint32_t fl_mc_workers(void);
int32_t  fl_mc_cores(void);
int32_t  fl_mc_big_cores(void);
int32_t  fl_mc_big_pinned(void);
int      fl_mc_submit(void (*fn)(uintptr_t), uintptr_t arg);
void     fl_mc_wait_all(void);

/* Runtime telemetry & optional Android ADPF helpers */
int32_t  fl_mc_adpf_active(void);
void     fl_adpf_init(uint32_t block_frames);
void     fl_adpf_report_ns(int64_t elapsed_ns, uint32_t block_frames);
void     fl_adpf_shutdown(void);
int      fl_mc_is_online(void);
void     fl_mc_get_telemetry(fl_mc_telemetry_t *out);

/* Legacy C1_ON / C1_RUN / C1_WAIT bridge over slot 0 */
int      fl_c1_on(void);
int      fl_c1_run(void (*fn)(uint32_t), uint32_t arg);
int      fl_c1_wait(void);

#ifndef MC_WORKERS
#define MC_WORKERS()       fl_mc_workers()
#endif
#ifndef MC_SUBMIT
#define MC_SUBMIT(fn, arg) fl_mc_submit((fn), (uintptr_t)(arg))
#endif
#ifndef MC_WAIT_ALL
#define MC_WAIT_ALL()      fl_mc_wait_all()
#endif
#ifndef C1_ON
#define C1_ON()            fl_c1_on()
#endif
#ifndef C1_RUN
#define C1_RUN(fn, arg)    fl_c1_run((fn), (arg))
#endif
#ifndef C1_WAIT
#define C1_WAIT()          fl_c1_wait()
#endif

#ifdef __cplusplus
}
#endif

#endif /* FL_MC_POSIX_H */
