/* SPDX-License-Identifier: MPL-2.0 OR GPL-3.0-only */
/* FL-Provenance: ORIGINAL_SOLO_AUTHORED */
/* Reusable POSIX / Linux ARM64 / Android / Win32 multi-core worker pool
 * for FrankenLucca Unleashed (Lote 0A). */

#if !defined(_WIN32) && !defined(_GNU_SOURCE)
#define _GNU_SOURCE
#endif

#include "fl_mc_posix.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#if defined(_WIN32)
#  ifndef WIN32_LEAN_AND_MEAN
#    define WIN32_LEAN_AND_MEAN
#  endif
#  include <windows.h>
#else
#  include <errno.h>
#  include <pthread.h>
#  include <sched.h>
#  include <stdatomic.h>
#  include <time.h>
#  include <unistd.h>
#  if defined(__ANDROID__)
#    include <dlfcn.h>
#  endif
#  if defined(__linux__) || defined(__ANDROID__)
#    include <linux/futex.h>
#    include <sys/resource.h>
#    include <sys/syscall.h>
#  endif
#endif

/* Slot states (POSIX futex state machine):
 *   0 = idle (awake/spinning)
 *   4 = idle (sleeping in futex / condvar)
 *   1 = job pending (worker executing / queued)
 *   3 = job pending + coordinator waiting in futex
 *   2 = shutdown requested */
enum {
    FL_ST_IDLE         = 0u,
    FL_ST_PENDING      = 1u,
    FL_ST_STOP         = 2u,
    FL_ST_PENDING_WAIT = 3u,
    FL_ST_IDLE_SLEEP   = 4u
};

#if defined(_WIN32)

typedef struct {
    CRITICAL_SECTION   cs;
    CONDITION_VARIABLE cv_worker;
    CONDITION_VARIABLE cv_done;
    uint32_t           state;
    void             (*fn)(uintptr_t);
    uintptr_t          arg;
    uint32_t           index;
    int                pin_big;
    uint64_t           completed;
    HANDLE             thread;
} fl_mc_slot_t;

static fl_mc_slot_t fl_mc_slots[FL_MC_MAX_WORKERS];
static uint32_t     fl_mc_nworkers;
static uint32_t     fl_mc_dispatched_mask;
static int          fl_mc_started;
static int          fl_mc_online;
static int          fl_mc_big_cores_count;
static int          fl_mc_big_pinned_workers;
static uint64_t     fl_mc_jobs_submitted;
static uint64_t     fl_mc_wait_calls;

#if defined(__aarch64__) && (defined(__GNUC__) || defined(__clang__))
static void fl_mc_enable_ftz(void)
{
    uint64_t fpcr = 0u;
    __asm__ __volatile__("mrs %0, fpcr" : "=r"(fpcr));
    if ((fpcr & (1ull << 24)) == 0u) {
        uint64_t next = fpcr | (1ull << 24);
        __asm__ __volatile__("msr fpcr, %0" : : "r"(next));
    }
}
#elif defined(__SSE2__) || defined(_M_X64) || (defined(_M_IX86_FP) && _M_IX86_FP >= 2)
#include <xmmintrin.h>
static void fl_mc_enable_ftz(void)
{
    _mm_setcsr(_mm_getcsr() | 0x8040u);
}
#else
static void fl_mc_enable_ftz(void) {}
#endif

static DWORD WINAPI fl_mc_worker_win32(LPVOID arg_ptr)
{
    fl_mc_slot_t *s = (fl_mc_slot_t *)arg_ptr;
    fl_mc_enable_ftz();
    for (;;) {
        void (*fn)(uintptr_t);
        uintptr_t arg;

        EnterCriticalSection(&s->cs);
        while (s->state == FL_ST_IDLE)
            SleepConditionVariableCS(&s->cv_worker, &s->cs, INFINITE);
        if (s->state == FL_ST_STOP) {
            LeaveCriticalSection(&s->cs);
            break;
        }
        fn = s->fn;
        arg = s->arg;
        LeaveCriticalSection(&s->cs);

        if (fn)
            fn(arg);

        EnterCriticalSection(&s->cs);
        s->completed++;
        if (s->state == FL_ST_STOP) {
            WakeAllConditionVariable(&s->cv_done);
            LeaveCriticalSection(&s->cs);
            break;
        }
        s->state = FL_ST_IDLE;
        WakeAllConditionVariable(&s->cv_done);
        LeaveCriticalSection(&s->cs);
    }
    return 0;
}

void fl_mc_init(void)
{
    SYSTEM_INFO si;
    DWORD ncpu;
    uint32_t nw = 0u;
    uint32_t i;

    if (fl_mc_started) {
        fl_mc_online = (fl_mc_nworkers > 0u);
        return;
    }

    GetSystemInfo(&si);
    ncpu = si.dwNumberOfProcessors;
    if (ncpu >= 2u) {
        nw = (uint32_t)(ncpu - 1u);
        if (nw > FL_MC_MAX_WORKERS)
            nw = FL_MC_MAX_WORKERS;
    }

    fl_mc_big_cores_count = (int)(ncpu > 0u ? ncpu : 1u);
    fl_mc_nworkers = 0u;
    fl_mc_big_pinned_workers = 0;
    fl_mc_dispatched_mask = 0u;
    fl_mc_jobs_submitted = 0u;
    fl_mc_wait_calls = 0u;

    for (i = 0u; i < nw; i++) {
        fl_mc_slot_t *s = &fl_mc_slots[i];
        memset(s, 0, sizeof *s);
        InitializeCriticalSection(&s->cs);
        InitializeConditionVariable(&s->cv_worker);
        InitializeConditionVariable(&s->cv_done);
        s->state = FL_ST_IDLE;
        s->index = i;
        s->pin_big = (fl_mc_big_cores_count >= 2 && (int)i < fl_mc_big_cores_count) ? 1 : 0;
        s->thread = CreateThread(NULL, 0, fl_mc_worker_win32, s, 0, NULL);
        if (!s->thread) {
            DeleteCriticalSection(&s->cs);
            break;
        }
        SetThreadPriority(s->thread, THREAD_PRIORITY_HIGHEST);
        if (s->pin_big)
            fl_mc_big_pinned_workers++;
        fl_mc_nworkers++;
    }
    fl_mc_started = (fl_mc_nworkers > 0u);
    fl_mc_online = fl_mc_started;
}

void fl_mc_shutdown(void)
{
    uint32_t i;
    fl_adpf_shutdown();
    if (!fl_mc_started) {
        fl_mc_online = 0;
        return;
    }
    fl_mc_online = 0;
    fl_mc_wait_all();
    for (i = 0u; i < fl_mc_nworkers; i++) {
        fl_mc_slot_t *s = &fl_mc_slots[i];
        EnterCriticalSection(&s->cs);
        s->state = FL_ST_STOP;
        WakeConditionVariable(&s->cv_worker);
        LeaveCriticalSection(&s->cs);
    }
    for (i = 0u; i < fl_mc_nworkers; i++) {
        fl_mc_slot_t *s = &fl_mc_slots[i];
        if (s->thread) {
            WaitForSingleObject(s->thread, INFINITE);
            CloseHandle(s->thread);
            s->thread = NULL;
        }
        DeleteCriticalSection(&s->cs);
    }
    fl_mc_started = 0;
    fl_mc_nworkers = 0u;
    fl_mc_dispatched_mask = 0u;
}

int fl_mc_submit(void (*fn)(uintptr_t), uintptr_t arg)
{
    uint32_t i;
    if (!fl_mc_online)
        return 0;
    for (i = 0u; i < fl_mc_nworkers; i++) {
        fl_mc_slot_t *s;
        if (fl_mc_dispatched_mask & (1u << i))
            continue;
        s = &fl_mc_slots[i];
        EnterCriticalSection(&s->cs);
        if (s->state != FL_ST_IDLE) {
            LeaveCriticalSection(&s->cs);
            continue;
        }
        s->fn = fn;
        s->arg = arg;
        s->state = FL_ST_PENDING;
        fl_mc_dispatched_mask |= (1u << i);
        fl_mc_jobs_submitted++;
        WakeConditionVariable(&s->cv_worker);
        LeaveCriticalSection(&s->cs);
        return 1;
    }
    return 0;
}

void fl_mc_wait_all(void)
{
    uint32_t i;
    uint32_t mask = fl_mc_dispatched_mask;
    if (!mask)
        return;
    fl_mc_wait_calls++;
    for (i = 0u; i < fl_mc_nworkers; i++) {
        fl_mc_slot_t *s;
        if (!(mask & (1u << i)))
            continue;
        s = &fl_mc_slots[i];
        EnterCriticalSection(&s->cs);
        while (s->state != FL_ST_IDLE && s->state != FL_ST_STOP)
            SleepConditionVariableCS(&s->cv_done, &s->cs, INFINITE);
        LeaveCriticalSection(&s->cs);
    }
    fl_mc_dispatched_mask = 0u;
}

#else /* POSIX (Linux ARM64 SBC, Android ARM64, macOS/BSD) */

typedef struct {
    _Alignas(64) _Atomic uint32_t state;
    void (*fn)(uintptr_t);
    uintptr_t arg;
    _Atomic int32_t tid;
    _Atomic uint64_t completed;
    uint32_t index;
    int pin_big;
    pthread_t thread;
#if !(defined(__linux__) || defined(__ANDROID__))
    pthread_mutex_t mu;
    pthread_cond_t  cv;
#endif
} fl_mc_slot_t;

static fl_mc_slot_t fl_mc_slots[FL_MC_MAX_WORKERS];
static uint32_t     fl_mc_nworkers;
static uint32_t     fl_mc_dispatched_mask;
static int          fl_mc_started;
static int          fl_mc_online;
static int          fl_mc_big_cores_count;
static int          fl_mc_big_pinned_workers;
static uint64_t     fl_mc_jobs_submitted;
static uint64_t     fl_mc_wait_calls;

#if defined(__linux__) || defined(__ANDROID__)
static cpu_set_t fl_mc_big_mask;
static cpu_set_t fl_mc_all_mask;
static int       fl_mc_has_big_mask;
static int       fl_mc_has_all_mask;

static inline void fl_futex_wait(_Atomic uint32_t *addr, uint32_t expected)
{
    syscall(SYS_futex, (void *)addr, FUTEX_WAIT_PRIVATE, (int)expected, NULL, NULL, 0);
}

static inline void fl_futex_wake(_Atomic uint32_t *addr, int count)
{
    syscall(SYS_futex, (void *)addr, FUTEX_WAKE_PRIVATE, count, NULL, NULL, 0);
}

static uint32_t fl_read_sysfs_u32(const char *path)
{
    FILE *f = fopen(path, "r");
    unsigned long v = 0ul;
    if (!f)
        return 0u;
    if (fscanf(f, "%lu", &v) != 1)
        v = 0ul;
    fclose(f);
    return (uint32_t)v;
}

static void fl_probe_cpu_topology(uint32_t *out_workers, int *out_big_cores)
{
    cpu_set_t proc_mask;
    int have_proc = (sched_getaffinity(0, sizeof proc_mask, &proc_mask) == 0);
    uint32_t freq[FL_MC_MAX_CPUS];
    uint8_t online[FL_MC_MAX_CPUS];
    uint32_t max_khz = 0u, min_khz = 0xFFFFFFFFu;
    uint32_t n_allowed = 0u, n_big = 0u, i;
    long nconf;
    uint32_t nscan;

    CPU_ZERO(&fl_mc_big_mask);
    CPU_ZERO(&fl_mc_all_mask);
    fl_mc_has_big_mask = 0;
    fl_mc_has_all_mask = 0;
    memset(freq, 0, sizeof freq);
    memset(online, 0, sizeof online);

    nconf = sysconf(_SC_NPROCESSORS_CONF);
    nscan = (nconf > 0 && nconf <= (long)FL_MC_MAX_CPUS) ? (uint32_t)nconf : FL_MC_MAX_CPUS;

    for (i = 0u; i < nscan; i++) {
        char path[96];
        FILE *fo;
        int is_on = 1;
        if (have_proc && !CPU_ISSET((int)i, &proc_mask))
            continue;
        snprintf(path, sizeof path, "/sys/devices/system/cpu/cpu%u/online", i);
        fo = fopen(path, "r");
        if (fo) {
            if (fscanf(fo, "%d", &is_on) != 1)
                is_on = 1;
            fclose(fo);
        } else {
            snprintf(path, sizeof path, "/sys/devices/system/cpu/cpu%u/cpufreq/cpuinfo_max_freq", i);
            if (i > 0u && fl_read_sysfs_u32(path) == 0u) {
                long nonl = sysconf(_SC_NPROCESSORS_ONLN);
                if (nonl > 0 && i >= (uint32_t)nonl)
                    is_on = 0;
            }
        }
        if (!is_on)
            continue;

        online[i] = 1u;
        CPU_SET((int)i, &fl_mc_all_mask);
        n_allowed++;

        snprintf(path, sizeof path, "/sys/devices/system/cpu/cpu%u/cpufreq/cpuinfo_max_freq", i);
        freq[i] = fl_read_sysfs_u32(path);
        if (freq[i] > max_khz)
            max_khz = freq[i];
        if (freq[i] > 0u && freq[i] < min_khz)
            min_khz = freq[i];
    }

    if (n_allowed == 0u) {
        long nonl = sysconf(_SC_NPROCESSORS_ONLN);
        if (nonl < 1)
            nonl = 1;
        n_allowed = (uint32_t)nonl;
        if (n_allowed > FL_MC_MAX_CPUS)
            n_allowed = FL_MC_MAX_CPUS;
        for (i = 0u; i < n_allowed; i++) {
            online[i] = 1u;
            CPU_SET((int)i, &fl_mc_all_mask);
        }
    }
    fl_mc_has_all_mask = (n_allowed > 0u);

    if (max_khz > 0u && min_khz < max_khz) {
        /* Consider cores within >=70% of peak frequency (Prime + Big/Mid performance tiers). */
        uint32_t thresh = (max_khz * 70u) / 100u;
        for (i = 0u; i < nscan; i++) {
            if (online[i] && freq[i] >= thresh) {
                CPU_SET((int)i, &fl_mc_big_mask);
                n_big++;
            }
        }
    } else {
        fl_mc_big_mask = fl_mc_all_mask;
        n_big = n_allowed;
    }
    fl_mc_has_big_mask = (n_big > 0u);

    {
        uint32_t w = 0u;
        if (n_allowed >= 2u) {
            if (n_big >= 4u) {
                /* Match Big/Prime cluster without oversubscribing slow LITTLE cores:
                 * 4 Big/Prime (e.g. Pi 5 Cortex-A76) -> 3 workers (+1 coordinator = 4C),
                 * 6+ Big/Perf -> 5..6 workers (+1 coordinator). */
                w = n_big - 1u;
            } else {
                w = n_allowed - 1u;
                if (w > 4u)
                    w = 4u;
            }
            if (w > FL_MC_MAX_WORKERS)
                w = FL_MC_MAX_WORKERS;
            if (w == 0u)
                w = 1u;
        }
        *out_workers = w;
        *out_big_cores = (int)n_big;
    }
}
#endif

static void *fl_mc_worker(void *arg_ptr)
{
    fl_mc_slot_t *s = (fl_mc_slot_t *)arg_ptr;
#if defined(__aarch64__) && (defined(__GNUC__) || defined(__clang__))
    {
        uint64_t fpcr = 0u;
        __asm__ __volatile__("mrs %0, fpcr" : "=r"(fpcr));
        if ((fpcr & (1ull << 24)) == 0u) {
            uint64_t next = fpcr | (1ull << 24);
            __asm__ __volatile__("msr fpcr, %0" : : "r"(next));
        }
    }
#elif defined(__SSE2__)
    {
        unsigned int mxcsr = 0u;
        __asm__ __volatile__("stmxcsr %0" : "=m"(mxcsr));
        mxcsr |= 0x8040u;
        __asm__ __volatile__("ldmxcsr %0" : : "m"(mxcsr));
    }
#endif
#if defined(__linux__) || defined(__ANDROID__)
    {
        char tname[16];
        struct sched_param sp;
        snprintf(tname, sizeof tname, "fl_mc_%u", s->index);
        pthread_setname_np(pthread_self(), tname);
        atomic_store_explicit(&s->tid, (int32_t)syscall(SYS_gettid), memory_order_release);

        if (s->pin_big && fl_mc_has_big_mask)
            sched_setaffinity(0, sizeof fl_mc_big_mask, &fl_mc_big_mask);
        else if (fl_mc_has_all_mask)
            sched_setaffinity(0, sizeof fl_mc_all_mask, &fl_mc_all_mask);

        memset(&sp, 0, sizeof sp);
        sp.sched_priority = 2;
        if (pthread_setschedparam(pthread_self(), SCHED_FIFO, &sp) != 0)
            setpriority(PRIO_PROCESS, (id_t)syscall(SYS_gettid), -19);
    }
#endif

    for (;;) {
        uint32_t st = atomic_load_explicit(&s->state, memory_order_acquire);
        uint32_t spin = 0u;
        while (st == FL_ST_IDLE) {
            if (spin < 64u) {
                spin++;
#if defined(__aarch64__)
                __asm__ volatile("yield" ::: "memory");
#endif
                st = atomic_load_explicit(&s->state, memory_order_acquire);
            } else {
                uint32_t exp = FL_ST_IDLE;
                if (atomic_compare_exchange_strong_explicit(
                        &s->state, &exp, FL_ST_IDLE_SLEEP,
                        memory_order_acq_rel, memory_order_acquire)) {
#if defined(__linux__) || defined(__ANDROID__)
                    do {
                        fl_futex_wait(&s->state, FL_ST_IDLE_SLEEP);
                        st = atomic_load_explicit(&s->state, memory_order_acquire);
                    } while (st == FL_ST_IDLE_SLEEP);
#else
                    pthread_mutex_lock(&s->mu);
                    st = atomic_load_explicit(&s->state, memory_order_acquire);
                    while (st == FL_ST_IDLE_SLEEP) {
                        pthread_cond_wait(&s->cv, &s->mu);
                        st = atomic_load_explicit(&s->state, memory_order_acquire);
                    }
                    pthread_mutex_unlock(&s->mu);
#endif
                } else {
                    st = exp;
                }
            }
        }
        if (st == FL_ST_STOP)
            break;

        if (s->fn)
            s->fn(s->arg);
        atomic_fetch_add_explicit(&s->completed, 1u, memory_order_relaxed);

        {
            uint32_t exp = FL_ST_PENDING;
            uint32_t prev = FL_ST_PENDING;
            if (!atomic_compare_exchange_strong_explicit(
                    &s->state, &exp, FL_ST_IDLE,
                    memory_order_acq_rel, memory_order_acquire)) {
                prev = exp;
                if (prev == FL_ST_STOP) {
                    break;
                }
                prev = atomic_exchange_explicit(&s->state, FL_ST_IDLE, memory_order_acq_rel);
                if (prev == FL_ST_STOP) {
                    atomic_store_explicit(&s->state, FL_ST_STOP, memory_order_release);
                    break;
                }
            }
#if defined(__linux__) || defined(__ANDROID__)
            if (prev == FL_ST_PENDING_WAIT)
                fl_futex_wake(&s->state, 1);
#else
            if (prev == FL_ST_PENDING_WAIT) {
                pthread_mutex_lock(&s->mu);
                pthread_cond_broadcast(&s->cv);
                pthread_mutex_unlock(&s->mu);
            }
#endif
        }
    }
    return NULL;
}

void fl_mc_init(void)
{
    uint32_t nw = 0u, i;
    int n_big = 1;

    if (fl_mc_started) {
        fl_mc_online = (fl_mc_nworkers > 0u);
        return;
    }

#if defined(__linux__) || defined(__ANDROID__)
    fl_probe_cpu_topology(&nw, &n_big);
#else
    {
        long ncpu = sysconf(_SC_NPROCESSORS_ONLN);
        if (ncpu >= 2) {
            nw = (uint32_t)(ncpu - 1);
            if (nw > FL_MC_MAX_WORKERS)
                nw = FL_MC_MAX_WORKERS;
            n_big = (int)ncpu;
        }
    }
#endif

    fl_mc_big_cores_count = n_big;
    fl_mc_nworkers = 0u;
    fl_mc_big_pinned_workers = 0;
    fl_mc_dispatched_mask = 0u;
    fl_mc_jobs_submitted = 0u;
    fl_mc_wait_calls = 0u;

    for (i = 0u; i < nw; i++) {
        fl_mc_slot_t *s = &fl_mc_slots[i];
        atomic_init(&s->state, FL_ST_IDLE);
        atomic_init(&s->tid, 0);
        atomic_init(&s->completed, 0u);
        s->fn = NULL;
        s->arg = 0u;
        s->index = i;
        s->pin_big = (n_big >= 2 && (int)i < n_big) ? 1 : 0;
#if !(defined(__linux__) || defined(__ANDROID__))
        pthread_mutex_init(&s->mu, NULL);
        pthread_cond_init(&s->cv, NULL);
#endif
        if (pthread_create(&s->thread, NULL, fl_mc_worker, s) != 0) {
#if !(defined(__linux__) || defined(__ANDROID__))
            pthread_cond_destroy(&s->cv);
            pthread_mutex_destroy(&s->mu);
#endif
            break;
        }
        if (s->pin_big)
            fl_mc_big_pinned_workers++;
        fl_mc_nworkers++;
    }
    fl_mc_started = (fl_mc_nworkers > 0u);
    fl_mc_online = fl_mc_started;
#if defined(__linux__) || defined(__ANDROID__)
    /* Briefly wait for worker threads to publish their kernel TIDs so ADPF includes them. */
    for (i = 0u; i < fl_mc_nworkers; i++) {
        uint32_t spins = 0u;
        while (atomic_load_explicit(&fl_mc_slots[i].tid, memory_order_acquire) <= 0 && spins < 200u) {
            struct timespec ts = { 0, 250000L }; /* 0.25 ms */
            nanosleep(&ts, NULL);
            spins++;
        }
    }
#endif
}

void fl_mc_shutdown(void)
{
    uint32_t i;
    fl_adpf_shutdown();
    if (!fl_mc_started) {
        fl_mc_online = 0;
        return;
    }
    fl_mc_online = 0;
    fl_mc_wait_all();
    for (i = 0u; i < fl_mc_nworkers; i++) {
        fl_mc_slot_t *s = &fl_mc_slots[i];
        uint32_t prev = atomic_exchange_explicit(&s->state, FL_ST_STOP, memory_order_acq_rel);
#if defined(__linux__) || defined(__ANDROID__)
        if (prev == FL_ST_IDLE_SLEEP || prev == FL_ST_PENDING_WAIT)
            fl_futex_wake(&s->state, 1);
#else
        if (prev == FL_ST_IDLE_SLEEP || prev == FL_ST_PENDING_WAIT) {
            pthread_mutex_lock(&s->mu);
            pthread_cond_broadcast(&s->cv);
            pthread_mutex_unlock(&s->mu);
        }
#endif
    }
    for (i = 0u; i < fl_mc_nworkers; i++) {
        pthread_join(fl_mc_slots[i].thread, NULL);
#if !(defined(__linux__) || defined(__ANDROID__))
        pthread_cond_destroy(&fl_mc_slots[i].cv);
        pthread_mutex_destroy(&fl_mc_slots[i].mu);
#endif
    }
    fl_mc_started = 0;
    fl_mc_nworkers = 0u;
    fl_mc_dispatched_mask = 0u;
}

int fl_mc_submit(void (*fn)(uintptr_t), uintptr_t arg)
{
    uint32_t i;
    if (!fl_mc_online)
        return 0;
    for (i = 0u; i < fl_mc_nworkers; i++) {
        fl_mc_slot_t *s;
        uint32_t cur, prev;
        if (fl_mc_dispatched_mask & (1u << i))
            continue;
        s = &fl_mc_slots[i];
        cur = atomic_load_explicit(&s->state, memory_order_acquire);
        if (cur != FL_ST_IDLE && cur != FL_ST_IDLE_SLEEP)
            continue;
        s->fn = fn;
        s->arg = arg;
        fl_mc_dispatched_mask |= (1u << i);
        fl_mc_jobs_submitted++;
        prev = atomic_exchange_explicit(&s->state, FL_ST_PENDING, memory_order_acq_rel);
#if defined(__linux__) || defined(__ANDROID__)
        if (prev == FL_ST_IDLE_SLEEP)
            fl_futex_wake(&s->state, 1);
#else
        if (prev == FL_ST_IDLE_SLEEP) {
            pthread_mutex_lock(&s->mu);
            pthread_cond_signal(&s->cv);
            pthread_mutex_unlock(&s->mu);
        }
#endif
        return 1;
    }
    return 0;
}

void fl_mc_wait_all(void)
{
    uint32_t i;
    uint32_t mask = fl_mc_dispatched_mask;
    if (!mask)
        return;
    fl_mc_wait_calls++;
    for (i = 0u; i < fl_mc_nworkers; i++) {
        fl_mc_slot_t *s;
        uint32_t spin = 0u;
        if (!(mask & (1u << i)))
            continue;
        s = &fl_mc_slots[i];
        for (;;) {
            uint32_t st = atomic_load_explicit(&s->state, memory_order_acquire);
            if (st == FL_ST_IDLE || st == FL_ST_IDLE_SLEEP || st == FL_ST_STOP)
                break;
            if (spin < 32u) {
                spin++;
#if defined(__aarch64__)
                __asm__ volatile("yield" ::: "memory");
#endif
                continue;
            }
            if (st == FL_ST_PENDING) {
                uint32_t exp = FL_ST_PENDING;
                if (!atomic_compare_exchange_strong_explicit(
                        &s->state, &exp, FL_ST_PENDING_WAIT,
                        memory_order_acq_rel, memory_order_acquire))
                    continue;
                st = FL_ST_PENDING_WAIT;
            }
            if (st == FL_ST_PENDING_WAIT) {
#if defined(__linux__) || defined(__ANDROID__)
                fl_futex_wait(&s->state, FL_ST_PENDING_WAIT);
#else
                pthread_mutex_lock(&s->mu);
                while (atomic_load_explicit(&s->state, memory_order_acquire) == FL_ST_PENDING_WAIT)
                    pthread_cond_wait(&s->cv, &s->mu);
                pthread_mutex_unlock(&s->mu);
#endif
            }
        }
    }
    fl_mc_dispatched_mask = 0u;
}

#endif /* _WIN32 */

/* ------------------------------- Common queries, C1 bridge & telemetry --- */

uint32_t fl_mc_workers(void)
{
    return fl_mc_online ? fl_mc_nworkers : 0u;
}

int32_t fl_mc_cores(void)
{
    return fl_mc_online ? (1 + (int32_t)fl_mc_nworkers) : 1;
}

int32_t fl_mc_big_cores(void)
{
    return fl_mc_big_cores_count > 0 ? fl_mc_big_cores_count : 1;
}

int32_t fl_mc_big_pinned(void)
{
    return fl_mc_online ? fl_mc_big_pinned_workers : 0;
}

int fl_mc_is_online(void)
{
    return fl_mc_online;
}

void fl_mc_get_telemetry(fl_mc_telemetry_t *out)
{
    uint32_t i;
    uint64_t done = 0u;
    if (!out)
        return;
    for (i = 0u; i < fl_mc_nworkers; i++) {
#if defined(_WIN32)
        done += fl_mc_slots[i].completed;
#else
        done += atomic_load_explicit(&fl_mc_slots[i].completed, memory_order_relaxed);
#endif
    }
    out->online         = fl_mc_online ? 1u : 0u;
    out->workers        = fl_mc_workers();
    out->cores          = fl_mc_cores();
    out->big_cores      = fl_mc_big_cores();
    out->big_pinned     = fl_mc_big_pinned();
    out->adpf_active    = fl_mc_adpf_active();
    out->jobs_submitted = fl_mc_jobs_submitted;
    out->jobs_completed = done;
    out->wait_calls     = fl_mc_wait_calls;
}

static void (*fl_c1_legacy_fn)(uint32_t);

static void fl_c1_legacy_thunk(uintptr_t arg)
{
    if (fl_c1_legacy_fn)
        fl_c1_legacy_fn((uint32_t)arg);
}

int fl_c1_on(void)
{
    return fl_mc_online;
}

int fl_c1_run(void (*fn)(uint32_t), uint32_t arg)
{
    if (!fl_mc_online || fl_mc_dispatched_mask)
        return 0;
    fl_c1_legacy_fn = fn;
    return fl_mc_submit(fl_c1_legacy_thunk, (uintptr_t)arg);
}

int fl_c1_wait(void)
{
    fl_mc_wait_all();
    return 0;
}

/* --------------------------- Optional Android ADPF (APerformanceHint) --- */
#if defined(__ANDROID__)
typedef struct APerformanceHintManager APerformanceHintManager;
typedef struct APerformanceHintSession APerformanceHintSession;
typedef APerformanceHintManager *(*fl_adpf_get_mgr_t)(void);
typedef APerformanceHintSession *(*fl_adpf_create_t)(APerformanceHintManager *, const int32_t *, size_t, int64_t);
typedef int  (*fl_adpf_report_t)(APerformanceHintSession *, int64_t);
typedef int  (*fl_adpf_update_t)(APerformanceHintSession *, int64_t);
typedef void (*fl_adpf_close_t)(APerformanceHintSession *);

static void                     *fl_adpf_lib;
static int                       fl_adpf_probed;
static _Atomic int               fl_adpf_active;
static APerformanceHintSession  *fl_adpf_session;
static fl_adpf_report_t          fl_adpf_report;
static fl_adpf_update_t          fl_adpf_update;
static fl_adpf_close_t           fl_adpf_close;
static int64_t                   fl_adpf_target_ns;

static void fl_adpf_ensure(uint32_t block_frames)
{
    APerformanceHintManager *mgr;
    fl_adpf_get_mgr_t get_mgr;
    fl_adpf_create_t create_sess;
    int32_t tids[FL_MC_MAX_WORKERS + 1u];
    size_t ntids = 0u, i;
    int64_t target;

    if (fl_adpf_probed)
        return;
    fl_adpf_probed = 1;
    fl_adpf_lib = dlopen("libandroid.so", RTLD_NOW);
    if (!fl_adpf_lib)
        return;
    get_mgr     = (fl_adpf_get_mgr_t)dlsym(fl_adpf_lib, "APerformanceHint_getManager");
    create_sess = (fl_adpf_create_t)dlsym(fl_adpf_lib, "APerformanceHint_createSession");
    fl_adpf_report = (fl_adpf_report_t)dlsym(fl_adpf_lib, "APerformanceHint_reportActualWorkDuration");
    fl_adpf_update = (fl_adpf_update_t)dlsym(fl_adpf_lib, "APerformanceHint_updateTargetWorkDuration");
    fl_adpf_close  = (fl_adpf_close_t)dlsym(fl_adpf_lib, "APerformanceHint_closeSession");
    if (!get_mgr || !create_sess || !fl_adpf_report)
        return;
    mgr = get_mgr();
    if (!mgr)
        return;
    tids[ntids++] = (int32_t)syscall(SYS_gettid);
    for (i = 0u; i < fl_mc_nworkers && ntids < FL_MC_MAX_WORKERS + 1u; i++) {
        int32_t wtid = atomic_load_explicit(&fl_mc_slots[i].tid, memory_order_acquire);
        if (wtid > 0)
            tids[ntids++] = wtid;
    }
    target = (int64_t)((((uint64_t)(block_frames ? block_frames : 128u)) * 1000000000ull) / 44100ull);
    fl_adpf_session = create_sess(mgr, tids, ntids, target);
    if (fl_adpf_session) {
        fl_adpf_target_ns = target;
        atomic_store_explicit(&fl_adpf_active, 1, memory_order_release);
    }
}

void fl_adpf_init(uint32_t block_frames)
{
    /* Phase 1A RT-safety: probe libandroid.so / APerformanceHint off the audio thread. */
    fl_adpf_ensure(block_frames);
}

void fl_adpf_report_ns(int64_t elapsed_ns, uint32_t block_frames)
{
    int64_t target;
    if (!atomic_load_explicit(&fl_adpf_active, memory_order_acquire) ||
        !fl_adpf_session || !fl_adpf_report || elapsed_ns <= 0)
        return;
    target = (int64_t)((((uint64_t)(block_frames ? block_frames : 128u)) * 1000000000ull) / 44100ull);
    if (fl_adpf_update && target != fl_adpf_target_ns) {
        if (fl_adpf_update(fl_adpf_session, target) == 0)
            fl_adpf_target_ns = target;
    }
    fl_adpf_report(fl_adpf_session, elapsed_ns);
}

void fl_adpf_shutdown(void)
{
    atomic_store_explicit(&fl_adpf_active, 0, memory_order_release);
    if (fl_adpf_session && fl_adpf_close) {
        fl_adpf_close(fl_adpf_session);
        fl_adpf_session = NULL;
    }
    fl_adpf_target_ns = 0;
    fl_adpf_probed = 0;
    if (fl_adpf_lib) {
        dlclose(fl_adpf_lib);
        fl_adpf_lib = NULL;
    }
}

int32_t fl_mc_adpf_active(void)
{
    return atomic_load_explicit(&fl_adpf_active, memory_order_acquire) ? 1 : 0;
}

#else

void fl_adpf_init(uint32_t block_frames)
{
    (void)block_frames;
}

void fl_adpf_report_ns(int64_t elapsed_ns, uint32_t block_frames)
{
    (void)elapsed_ns;
    (void)block_frames;
}

void fl_adpf_shutdown(void) {}

int32_t fl_mc_adpf_active(void)
{
    return 0;
}

#endif /* __ANDROID__ */
