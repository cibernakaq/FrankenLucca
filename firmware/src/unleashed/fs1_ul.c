/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Felucca Unleashed Contributors
 *
 * Fantasy CFW shared folder interface (rfm1_host_1 / capability "fs1", VIRTUAL-CARTS.md).
 * Provides asynchronous, non-blocking access to unlimited user files under /data/:
 *   /data/projects/<name>.f11   - Full FUN11 multi-track projects
 *   /data/patterns/<name>.fpt   - Full per-track 1024-step patterns + timing + track motion
 *   /data/songs/<name>.fsg      - 127-section Song chains
 *   /data/p600/<name>.syx       - Prophet-600 Sequential / GliGli SysEx patches & banks
 * Never blocks the audio ISR; degrades gracefully on FS_ENOFOLDER or non-fs1 hosts. */
#ifndef UNLEASHED_FS1_UL_C
#define UNLEASHED_FS1_UL_C

#include "ul_f12_ulp3.h"

enum {
    FS1_OP_STAT = 1,
    FS1_OP_LIST = 2,
    FS1_OP_READ = 3,
    FS1_OP_WRITE = 4,
    FS1_OP_DELETE = 5,
    FS1_OP_MKDIR = 6
};

enum {
    FS1_OK = 0,
    FS1_PENDING = -1,
    FS1_ENOENT = -2,
    FS1_EACCES = -3,
    FS1_EIO = -4,
    FS1_ENOSPC = -5,
    FS1_EBUSY = -6,
    FS1_ECANCELED = -7,
    FS1_ENOFOLDER = -8
};

enum {
    FS1_KIND_PROJ = 0,
    FS1_KIND_PAT  = 1,
    FS1_KIND_SONG = 2,
    FS1_KIND_P600 = 3,
    FS1_KIND_WTAB = 4,
    FS1_KIND_SMP  = 5,
    FS1_KIND_PRST = 6,
    FS1_KIND_TXT  = 7,
    FS1_KIND_TUN  = 8,
    FS1_KIND_MIDI = 9,
    FS1_KIND_PHR  = 10
};

#define FS1_MAX_FILES 1024u
#define FS1_MAX_BANK  512u
#define FS1_MAX_LIB   4096u
#define FS1_LIB_BLOB_CAP (1024u * 1024u)
#if !defined(__PI32V2__)
#define FS1_NAME_LEN  64u
#else
#define FS1_NAME_LEN  24u
#endif
#if !defined(__PI32V2__)
#define FS1_BUF_CAP   (2048u * 1024u)
#else
#define FS1_BUF_CAP   (2048u * 1024u)
#endif
_Static_assert(FS1_BUF_CAP >= 262144u, "FS1_BUF_CAP must be >= 256 KiB for .f12 / ULP3");
#define FS1_CHUNK_CAP (512u * 1024u)
#define FS1_SOUNDFONTS_DIR "/data/soundfonts"
#define FS1_VOCODER_DIR    "/data/vocoder"

static const char *const FS1_DIRS[FS1_KIND_N] = {
    "/data/projects",
    "/data/patterns",
    "/data/songs",
    "/data/p600",
    "/data/wavetables",
    "/data/samples",
    "/data/presets",
    "/data/text",
    "/data/tunings",
    "/data/midi",
    "/data/phrases"
};
static const char *const FS1_EXTS[FS1_KIND_N] = {
    ".f11",
    ".fpt",
    ".fsg",
    ".syx",
    ".wt",
    ".wav",
    ".u1p",
    ".txt",
    ".scl",
    ".mid",
    ".fpt"
};
static const char *const FS1_KIND_SHORT[FS1_KIND_N] = {
    "PROJ",
    "PAT",
    "SONG",
    "P600",
    "WTAB",
    "SAMP",
    "PRST",
    "TEXT",
    "TUNE",
    "MIDI",
    "PHR"
};

#if defined(__wasm32__) && defined(FM1CORE_RFM1)
#ifdef __attribute__
#pragma push_macro("__attribute__")
#undef __attribute__
#define FS1_RESTORE_ATTR 1
#endif
__attribute__((import_module("rfm1_host_1"), import_name("fs_request")))
extern int32_t rfm1_fs_request(int32_t op, const char *path, int32_t path_len,
                               int64_t offset, void *buf, int32_t len);
__attribute__((import_module("rfm1_host_1"), import_name("fs_poll")))
extern int32_t rfm1_fs_poll(int32_t id);
__attribute__((import_module("rfm1_host_1"), import_name("fs_cancel")))
extern void rfm1_fs_cancel(int32_t id);
__attribute__((import_module("rfm1_host_1"), import_name("fs_changed")))
extern int32_t rfm1_fs_changed(void);
#ifdef FS1_RESTORE_ATTR
#pragma pop_macro("__attribute__")
#undef FS1_RESTORE_ATTR
#endif
#elif defined(FM1CORE_NATIVE_FS1)
extern int32_t fl_native_fs_request(int32_t op, const char *path, int32_t path_len,
                                    int64_t offset, void *buf, int32_t len);
extern int32_t fl_native_fs_poll(int32_t id);
extern void fl_native_fs_cancel(int32_t id);
extern int32_t fl_native_fs_changed(void);
static int32_t rfm1_fs_request(int32_t op, const char *path, int32_t path_len,
                               int64_t offset, void *buf, int32_t len)
{
    return fl_native_fs_request(op, path, path_len, offset, buf, len);
}
static int32_t rfm1_fs_poll(int32_t id) { return fl_native_fs_poll(id); }
static void rfm1_fs_cancel(int32_t id) { fl_native_fs_cancel(id); }
static int32_t rfm1_fs_changed(void) { return fl_native_fs_changed(); }
#else
static int32_t rfm1_fs_request(int32_t op, const char *path, int32_t path_len,
                               int64_t offset, void *buf, int32_t len)
{
    (void)op; (void)path; (void)path_len; (void)offset; (void)buf; (void)len;
    return FS1_ENOFOLDER;
}
static int32_t rfm1_fs_poll(int32_t id) { (void)id; return FS1_ENOFOLDER; }
static void rfm1_fs_cancel(int32_t id) { (void)id; }
static int32_t rfm1_fs_changed(void) { return 0; }
#endif

enum {
    FS1_JOB_NONE = 0,
    FS1_JOB_MKDIR,
    FS1_JOB_LIST,
    FS1_JOB_WRITE,
    FS1_JOB_READ,
    FS1_JOB_DELETE
};

typedef void (*fs1_done_fn)(int rc, uint32_t bytes);

#include "ul_preset_v2.h"

static struct {
    uint8_t ready;          /* 1 after folder probed and /data subdirs checked */
    uint8_t available;      /* 1 if host has RemoteFM1 folder active */
    uint8_t kind;           /* selected browser category FS1_KIND_* */
    uint16_t cursor[FS1_KIND_N];
    uint16_t count[FS1_KIND_N];
    uint8_t scanned[FS1_KIND_N];
    char names[FS1_KIND_N][FS1_MAX_FILES][FS1_NAME_LEN];
    uint8_t smp_list_sf2;
    uint8_t smp_in_sf2[FS1_MAX_FILES];
    int32_t last_changed;
    uint32_t ui_ver;
    uint8_t bank_open;      /* 0=files, 1=single ULB1/ULB2 bank_recs, 2=unified lib_recs */
    uint16_t bank_count;
    uint16_t bank_cur;
    char bank_file[FS1_NAME_LEN];
    ul_ulp1_rec_t bank_recs[FS1_MAX_BANK];
    int32_t bank_lib_idx[FS1_MAX_BANK];

    /* Batch auto-sync & deduplicated universal library (v0.34 -> v2.50 ULP2) */
    uint16_t lib_count;
    uint16_t lib_dedup_skip;
    uint16_t wt_dedup_skip;
    uint16_t prst_files_n;
    uint32_t prst_files_hash[FS1_MAX_FILES];
    uint32_t lib_hashes[FS1_MAX_LIB];
    ul_ulp1_rec_t lib_recs[FS1_MAX_LIB];
    ul_lib_meta_t lib_meta[FS1_MAX_LIB];
    uint32_t lib_blob_off[FS1_MAX_LIB];
    uint32_t lib_blob_len[FS1_MAX_LIB];
    uint32_t lib_blob_used;
    uint8_t sync_active;
    uint8_t sync_phase;     /* 0=idle, 1=scan wtab, 2=load wtab, 3=scan prst, 4=load prst, 5=scan tun, 6=load tun */
    uint8_t sync_manual;
    uint16_t sync_idx;
    uint16_t sync_added_prst;
    uint16_t sync_added_wt;
    uint16_t sync_added_tun;

    int32_t req_id;
    uint8_t job;
    uint8_t job_kind;
    uint8_t mkdir_step;
    uint8_t pend_op;
    uint8_t pend_kind;
    int32_t last_rc;
    char pend_name[FS1_NAME_LEN];
    uint32_t list_off;
    uint32_t job_len;
    uint32_t job_off;
    char job_path[96];
    fs1_done_fn cb;
    uint8_t buf[FS1_BUF_CAP];
    uint8_t list_buf[2048];
} fs1 __attribute__((section(".pool")));

static uint8_t lib_blob_pool[FS1_LIB_BLOB_CAP] __attribute__((section(".pool")));

static uint32_t fs1_str_len(const char *s)
{
    uint32_t n = 0;
    while (s[n]) n++;
    return n;
}

static int fs1_is_ext_ci(const char *name, const char *ext4)
{
    uint32_t nl = fs1_str_len(name), i;
    if (nl < 4u) return 0;
    for (i = 0u; i < 4u; i++) {
        char a = name[nl - 4u + i], b = ext4[i];
        if (a >= 'A' && a <= 'Z') a = (char)(a + 32);
        if (a != b) return 0;
    }
    return 1;
}

static void fs1_build_path(char *out, uint32_t cap, uint32_t kind, const char *name)
{
    const char *dir = FS1_DIRS[kind % FS1_KIND_N];
    const char *ext = FS1_EXTS[kind % FS1_KIND_N];
    uint32_t i = 0, j = 0, dl = fs1_str_len(dir), nl = fs1_str_len(name), el = fs1_str_len(ext);
    int has_ext = nl >= el;
    if ((kind == FS1_KIND_WTAB || kind == FS1_KIND_SMP) && fs1_is_ext_ci(name, ".wav")) {
        has_ext = 1;
    } else if (kind == FS1_KIND_SMP && fs1_is_ext_ci(name, ".sfz")) {
        has_ext = 1;
    } else if (kind == FS1_KIND_SMP && fs1_is_ext_ci(name, ".sf2")) {
        dir = FS1_SOUNDFONTS_DIR;
        dl = fs1_str_len(dir);
        has_ext = 1;
    } else if (kind == FS1_KIND_PROJ && fs1_is_ext_ci(name, ".f12")) {
        has_ext = 1;
    } else if (kind == FS1_KIND_TUN && fs1_is_ext_ci(name, ".kbm")) {
        has_ext = 1;
    } else if (kind == FS1_KIND_PRST &&
               (fs1_is_ext_ci(name, ".u2p") || fs1_is_ext_ci(name, ".u3p") || fs1_is_ext_ci(name, ".ulb") || fs1_is_ext_ci(name, ".u2b"))) {
        has_ext = 1;
    } else if (kind == FS1_KIND_MIDI && nl >= 5u && name[nl - 5u] == '.' && fs1_is_ext_ci(name, "midi")) {
        has_ext = 1;
    } else if (has_ext && nl >= el && name[nl - el] == '.' && ext[2] != name[nl - 1]) {
        /* keep explicit alt extension */
    } else if (has_ext) {
        for (j = 0; j < el; j++) {
            char a = name[nl - el + j], b = ext[j];
            if (a >= 'A' && a <= 'Z') a = (char)(a + 32);
            if (a != b) { has_ext = 0; break; }
        }
    }
    for (j = 0; j < dl && i + 2u < cap; j++) out[i++] = dir[j];
    out[i++] = '/';
    for (j = 0; j < nl && i + 1u < cap; j++) {
        char c = name[j];
        if (c == '/' || c == '\\' || c < 32) c = '_';
        out[i++] = c;
    }
    if (!has_ext)
        for (j = 0; j < el && i + 1u < cap; j++) out[i++] = ext[j];
    out[i] = 0;
}

static void fs1_invalidate_all(void)
{
    uint32_t k;
    for (k = 0; k < FS1_KIND_N; k++)
        fs1.scanned[k] = 0;
}

static int fs1_busy(void) { return fs1.job != FS1_JOB_NONE; }

static void fs1_cancel_job(void)
{
    if (fs1.req_id > 0)
        rfm1_fs_cancel(fs1.req_id);
    fs1.req_id = 0;
    fs1.job = FS1_JOB_NONE;
    fs1.cb = 0;
}

static int fs1_save_named(uint32_t kind, const char *name);
static int fs1_start_list(uint32_t kind);
static int fs1_start_read(uint32_t kind, const char *name, fs1_done_fn cb);
static void fs1_on_read_done(int rc, uint32_t bytes);

static void fs1_queue_boot_op(uint8_t op, uint32_t kind, const char *name)
{
    fs1.pend_op = op;
    fs1.pend_kind = (uint8_t)(kind % FS1_KIND_N);
    if (name && name[0])
        str_cpy(fs1.pend_name, name, sizeof fs1.pend_name);
    else
        fs1.pend_name[0] = 0;
}

static void fs1_sync_start(int manual);

static int fs1_voc_start_read(const char *name);

static int fs1_start_mkdir(uint32_t step)
{
    if (step >= FS1_KIND_N + 2u) {
        uint8_t pop = fs1.pend_op, pk = fs1.pend_kind;
        fs1.job = FS1_JOB_NONE;
        fs1.ready = 1;
        fs1.available = 1;
        fs1.pend_op = 0;
        if (pop == 1u)
            (void)fs1_save_named(pk, fs1.pend_name[0] ? fs1.pend_name : 0);
        else if (pop == 2u)
            (void)fs1_start_read(pk, fs1.pend_name, fs1_on_read_done);
        else if (pop == 3u)
            (void)fs1_start_list(pk);
        else if (pop == 4u)
            (void)fs1_voc_start_read(fs1.pend_name);
        else
            fs1_sync_start(0);
        return 0;
    }
    const char *dir = (step < FS1_KIND_N) ? FS1_DIRS[step]
                    : ((step == FS1_KIND_N) ? FS1_SOUNDFONTS_DIR : FS1_VOCODER_DIR);
    fs1.job = FS1_JOB_MKDIR;
    fs1.mkdir_step = (uint8_t)step;
    fs1.req_id = rfm1_fs_request(FS1_OP_MKDIR, dir, (int32_t)fs1_str_len(dir), 0, 0, 0);
    if (fs1.req_id <= 0) {
        if (fs1.req_id == FS1_ENOFOLDER)
            fs1.available = 0;
        fs1.job = FS1_JOB_NONE;
        fs1.ready = 1;
        fs1.pend_op = 0;
        return fs1.req_id;
    }
    fs1.available = 1;
    return 1;
}

static int fs1_start_list(uint32_t kind)
{
    const char *dir = FS1_DIRS[kind % FS1_KIND_N];
    if (fs1.job == FS1_JOB_MKDIR) {
        fs1_queue_boot_op(3u, kind, 0);
        return 1;
    }
    if (fs1_busy()) return FS1_EBUSY;
    fs1.job = FS1_JOB_LIST;
    fs1.job_kind = (uint8_t)(kind % FS1_KIND_N);
    fs1.list_off = 0;
    fs1.count[fs1.job_kind] = 0;
    fs1.scanned[fs1.job_kind] = 0;
    if (fs1.job_kind == FS1_KIND_SMP) {
        fs1.smp_list_sf2 = 0u;
        memset(fs1.smp_in_sf2, 0, sizeof fs1.smp_in_sf2);
    }
    fs1.req_id = rfm1_fs_request(FS1_OP_LIST, dir, (int32_t)fs1_str_len(dir),
                                 0, fs1.list_buf, (int32_t)sizeof fs1.list_buf);
    if (fs1.req_id <= 0) {
        int32_t rc = fs1.req_id;
        if (rc == FS1_ENOFOLDER) fs1.available = 0;
        fs1.job = FS1_JOB_NONE;
        return rc;
    }
    return 1;
}

static int fs1_start_write(uint32_t kind, const char *name, const void *data, uint32_t len, fs1_done_fn cb)
{
    uint32_t chunk;
    if (fs1_busy()) return FS1_EBUSY;
    if (!data || len > FS1_BUF_CAP) return FS1_EIO;
    fs1_build_path(fs1.job_path, sizeof fs1.job_path, kind, name);
    if (data != fs1.buf)
        memcpy(fs1.buf, data, len);
    fs1.job = FS1_JOB_WRITE;
    fs1.job_kind = (uint8_t)(kind % FS1_KIND_N);
    fs1.job_len = len;
    fs1.job_off = 0;
    fs1.cb = cb;
    chunk = len > FS1_CHUNK_CAP ? FS1_CHUNK_CAP : len;
    fs1.req_id = rfm1_fs_request(FS1_OP_WRITE, fs1.job_path, (int32_t)fs1_str_len(fs1.job_path),
                                 -1, fs1.buf, (int32_t)chunk);
    if (fs1.req_id <= 0) {
        int32_t rc = fs1.req_id;
        if (rc == FS1_ENOFOLDER) fs1.available = 0;
        fs1.job = FS1_JOB_NONE;
        if (cb) cb(rc, 0);
        return rc;
    }
    return 1;
}

static int fs1_start_read(uint32_t kind, const char *name, fs1_done_fn cb)
{
    uint32_t chunk;
    if (fs1.job == FS1_JOB_MKDIR) {
        fs1_queue_boot_op(2u, kind, name);
        return 1;
    }
    if (fs1_busy()) return FS1_EBUSY;
    fs1_build_path(fs1.job_path, sizeof fs1.job_path, kind, name);
    if (kind == FS1_KIND_SMP && fs1_is_ext_ci(name, ".sf2")) {
        uint32_t si;
        for (si = 0u; si < fs1.count[FS1_KIND_SMP]; si++) {
            if (strcmp(fs1.names[FS1_KIND_SMP][si], name) == 0 && !fs1.smp_in_sf2[si]) {
                snprintf(fs1.job_path, sizeof fs1.job_path, "%s/%s", FS1_DIRS[FS1_KIND_SMP], name);
                break;
            }
        }
    }
    fs1.job = FS1_JOB_READ;
    fs1.job_kind = (uint8_t)(kind % FS1_KIND_N);
    fs1.job_len = 0;
    fs1.job_off = 0;
    fs1.cb = cb;
    chunk = FS1_BUF_CAP > FS1_CHUNK_CAP ? FS1_CHUNK_CAP : FS1_BUF_CAP;
    fs1.req_id = rfm1_fs_request(FS1_OP_READ, fs1.job_path, (int32_t)fs1_str_len(fs1.job_path),
                                 0, fs1.buf, (int32_t)chunk);
    if (fs1.req_id <= 0) {
        int32_t rc = fs1.req_id;
        if (rc == FS1_ENOFOLDER) fs1.available = 0;
        fs1.job = FS1_JOB_NONE;
        if (cb) cb(rc, 0);
        return rc;
    }
    return 1;
}

static int fs1_start_delete(uint32_t kind, const char *name, fs1_done_fn cb)
{
    if (fs1_busy()) return FS1_EBUSY;
    fs1_build_path(fs1.job_path, sizeof fs1.job_path, kind, name);
    fs1.job = FS1_JOB_DELETE;
    fs1.job_kind = (uint8_t)(kind % FS1_KIND_N);
    fs1.cb = cb;
    fs1.req_id = rfm1_fs_request(FS1_OP_DELETE, fs1.job_path, (int32_t)fs1_str_len(fs1.job_path),
                                 0, 0, 0);
    if (fs1.req_id <= 0) {
        int32_t rc = fs1.req_id;
        if (rc == FS1_ENOFOLDER) fs1.available = 0;
        fs1.job = FS1_JOB_NONE;
        if (cb) cb(rc, 0);
        return rc;
    }
    return 1;
}

static void fs1_parse_list_chunk(uint32_t kind, uint32_t entries)
{
    uint32_t pos = 0, i;
    for (i = 0; i < entries && pos + 2u <= sizeof fs1.list_buf; i++) {
        uint8_t is_dir = fs1.list_buf[pos++];
        uint8_t nlen = fs1.list_buf[pos++];
        if (pos + nlen > sizeof fs1.list_buf) break;
        if (!is_dir && nlen > 0u && fs1.count[kind] < FS1_MAX_FILES) {
            uint32_t c = fs1.count[kind]++, k;
            uint32_t cp = nlen < FS1_NAME_LEN - 1u ? nlen : FS1_NAME_LEN - 1u;
            for (k = 0; k < cp; k++)
                fs1.names[kind][c][k] = (char)fs1.list_buf[pos + k];
            fs1.names[kind][c][cp] = 0;
            if (kind == FS1_KIND_SMP)
                fs1.smp_in_sf2[c] = fs1.smp_list_sf2;
        }
        pos += nlen;
    }
}

static void fs1_boot(void)
{
    memset(&fs1, 0, sizeof fs1);
    dwv_wt_names();
    fs1.last_changed = rfm1_fs_changed();
    (void)fs1_start_mkdir(0);
}

static uint8_t ul_usr_auto_slot __attribute__((section(".pool")));
static ul_usr_proj_t ul_usr_auto_cfg __attribute__((section(".pool")));

static void fs1_on_auto_smp_done(int rc, uint32_t bytes)
{
    uint32_t slot = ul_usr_auto_slot % UL_USR_SMP_SLOTS;
    if (rc == FS1_OK && bytes > 0u &&
        ul_usr_import_wav(slot, fs1.buf, bytes, ul_usr_auto_cfg.name)) {
        ul_usr_meta_t *m = &ul_usr_meta[slot];
        if (ul_usr_auto_cfg.root16 > 0)
            m->root16 = ul_usr_auto_cfg.root16;
        if (ul_usr_auto_cfg.loop_on && ul_usr_auto_cfg.loop_e > ul_usr_auto_cfg.loop_s + 16u &&
            ul_usr_auto_cfg.loop_e <= m->len) {
            m->loop_s  = ul_usr_auto_cfg.loop_s;
            m->loop_e  = ul_usr_auto_cfg.loop_e;
            m->loop_on = 1u;
        }
        fs1.ui_ver++;
        ui.force = 1;
    }
}

#ifdef UNLEASHED_UL_MULTISAMPLE_H
static uint8_t  fs1_sfz_pump_active __attribute__((section(".pool")));
static uint16_t fs1_sfz_pump_idx __attribute__((section(".pool")));
static int8_t   fs1_auto_sf2_preset __attribute__((section(".pool")));
static char     fs1_auto_sf2_name[UL_SFZ_PATH_LEN] __attribute__((section(".pool")));
static uint8_t  fs1_auto_sf2_retry __attribute__((section(".pool")));

static void fs1_on_auto_sf2_done(int rc, uint32_t bytes)
{
    if (rc == FS1_OK && bytes > 0u) {
        uint32_t npres = 0u, j;
        if (ul_sf2_load_from_memory(fs1.buf, bytes, (int)fs1_auto_sf2_preset, &npres) > 0) {
            ul_sfz_bank.manual_load = 0u;
            for (j = 0u; j + 1u < UL_SFZ_PATH_LEN && fs1_auto_sf2_name[j]; j++)
                ul_sfz_bank.source_file[j] = fs1_auto_sf2_name[j];
            ul_sfz_bank.source_file[j] = 0;
            fs1_sfz_pump_active = 0u;
            fs1.ui_ver++;
            ui.force = 1;
        }
    } else if (rc == FS1_ENOENT && !fs1_auto_sf2_retry && fs1_auto_sf2_name[0]) {
        /* Fallback: try /data/samples/<file>.sf2 if not found in /data/soundfonts */
        fs1_auto_sf2_retry = 1u;
        if (!fs1_busy()) {
            snprintf(fs1.job_path, sizeof fs1.job_path, "%s/%s", FS1_DIRS[FS1_KIND_SMP], fs1_auto_sf2_name);
            fs1.job = FS1_JOB_READ;
            fs1.job_kind = FS1_KIND_SMP;
            fs1.job_len = 0u;
            fs1.job_off = 0u;
            fs1.cb = fs1_on_auto_sf2_done;
            uint32_t chunk = FS1_BUF_CAP > FS1_CHUNK_CAP ? FS1_CHUNK_CAP : FS1_BUF_CAP;
            fs1.req_id = rfm1_fs_request(FS1_OP_READ, fs1.job_path, (int32_t)fs1_str_len(fs1.job_path),
                                         0, fs1.buf, (int32_t)chunk);
            if (fs1.req_id <= 0) {
                fs1.job = FS1_JOB_NONE;
                fs1.cb = 0;
            }
        }
    }
}
#endif

static uint32_t fs1_tts_trk = 0u;

static void fs1_on_tts_done(int rc, uint32_t bytes)
{
    int ok = 0;
    if (rc == FS1_OK && bytes > 0u) {
        if (ul_sing_load_wav_mem(fs1_tts_trk % NTRK, fs1.buf, bytes) > 0) {
            ok = 1;
            ui_message("TTS WAV LOADED");
        }
    }
    if (!ok)
        ui_message(rc == FS1_ENOENT ? "TTS WAV MISSING" : "TTS WAV ERR");
    fs1.ui_ver++;
    ui.force = 1;
}

static int fs1_tts_start_read(uint32_t ti)
{
    uint32_t i = 0u, j = 0u, chunk;
    const char *dir = FS1_VOCODER_DIR;
    const char *name = "tts_slot.wav";
    fs1_tts_trk = ti % NTRK;
    if (fs1_busy())
        return FS1_EBUSY;
    while (dir[j] && i + 2u < sizeof(fs1.job_path))
        fs1.job_path[i++] = dir[j++];
    fs1.job_path[i++] = '/';
    for (j = 0u; name[j] && i + 1u < sizeof(fs1.job_path); j++)
        fs1.job_path[i++] = name[j];
    fs1.job_path[i] = 0;
    fs1.job = FS1_JOB_READ;
    fs1.job_kind = FS1_KIND_SMP;
    fs1.job_len = 0u;
    fs1.job_off = 0u;
    fs1.cb = fs1_on_tts_done;
    chunk = FS1_BUF_CAP > FS1_CHUNK_CAP ? FS1_CHUNK_CAP : FS1_BUF_CAP;
    fs1.req_id = rfm1_fs_request(FS1_OP_READ, fs1.job_path, (int32_t)fs1_str_len(fs1.job_path),
                                 0, fs1.buf, (int32_t)chunk);
    if (fs1.req_id <= 0) {
        int32_t rc = fs1.req_id;
        if (rc == FS1_ENOFOLDER) fs1.available = 0;
        fs1.job = FS1_JOB_NONE;
        fs1.cb = 0;
        return rc;
    }
    return 1;
}

static void fs1_on_voc_done(int rc, uint32_t bytes)
{
    int ok = 0;
    if (rc == FS1_OK && bytes > 0u) {
        const char *base = fs1.job_path, *q = fs1.job_path;
        while (*q) { if (*q == '/') base = q + 1; q++; }
        if (ul_voc_load_audio_mem(fs1.buf, bytes, base) > 0) {
            uint32_t ti = song.sel % NTRK;
            ul_voc_cfg[ti].src = VOC_FILE;
            if (ul_voc_cfg[ti].mix == 0u)
                ul_voc_cfg[ti].mix = 100u;
            ok = 1;
            ui_message("VOC FILE LOADED");
        }
    }
    if (!ok)
        ui_message(rc == FS1_ENOENT ? "VOC FILE MISSING" : "VOC LOAD ERR");
    fs1.ui_ver++;
    ui.force = 1;
}

static int fs1_voc_start_read(const char *name)
{
    uint32_t i = 0u, j = 0u, chunk;
    const char *dir = FS1_VOCODER_DIR;
    if (!name || !name[0])
        return FS1_ENOENT;
    if (fs1.job == FS1_JOB_MKDIR) {
        fs1_queue_boot_op(4u, FS1_KIND_SMP, name);
        return 1;
    }
    if (fs1_busy())
        return FS1_EBUSY;
    while (dir[j] && i + 2u < sizeof(fs1.job_path))
        fs1.job_path[i++] = dir[j++];
    fs1.job_path[i++] = '/';
    for (j = 0u; name[j] && i + 1u < sizeof(fs1.job_path); j++) {
        char c = name[j];
        if (c == '\\') c = '/';
        if (c == '.' && name[j + 1u] == '.') continue;
        if (j == 0u && c == '/') continue;
        fs1.job_path[i++] = c;
    }
    fs1.job_path[i] = 0;
    fs1.job = FS1_JOB_READ;
    fs1.job_kind = FS1_KIND_SMP;
    fs1.job_len = 0u;
    fs1.job_off = 0u;
    fs1.cb = fs1_on_voc_done;
    chunk = FS1_BUF_CAP > FS1_CHUNK_CAP ? FS1_CHUNK_CAP : FS1_BUF_CAP;
    fs1.req_id = rfm1_fs_request(FS1_OP_READ, fs1.job_path, (int32_t)fs1_str_len(fs1.job_path),
                                 0, fs1.buf, (int32_t)chunk);
    if (fs1.req_id <= 0) {
        int32_t rc = fs1.req_id;
        if (rc == FS1_ENOFOLDER) fs1.available = 0;
        fs1.job = FS1_JOB_NONE;
        fs1.cb = 0;
        return rc;
    }
    return 1;
}

/* v5.47 NPU Studio Forge: atomic WAV auto-load from /data/samples/<name>.wav */
static uint8_t fs1_forge_target, fs1_forge_slot;
static char    fs1_forge_name[48];

static int ul_forge_load_wav_mem(uint8_t target, uint8_t slot, const uint8_t *buf, uint32_t bytes, const char *name)
{
    uint32_t s = (uint32_t)(slot % UL_USR_SMP_SLOTS);
    if (!buf || bytes < 44u || bytes > FS1_BUF_CAP)
        return 0;
    if (target == 0u) {
#ifdef UNLEASHED_UL_MULTISAMPLE_H
        if (ul_sfz_load_single_wav_mem((uint8_t)s, buf, bytes)) {
            if ((TSEL->eng_req % NENGINES) != ENGI_SAMPLE)
                set_engine(ENGI_SAMPLE);
            ui_message("FORGE -> SAMPLE");
            return 1;
        }
#endif
        return 0;
    }
    if (!ul_usr_import_wav(s, buf, bytes, (name && name[0]) ? name : "forge.wav"))
        return 0;
    if (target == 1u) {
        if ((TSEL->eng_req % NENGINES) != ENGI_GRNSM)
            set_engine(ENGI_GRNSM);
        TSEL->p[P_E1] = (int16_t)(8u + s);
        ui_message("FORGE -> GRNSM");
        return 1;
    }
    if (target == 2u) {
        slc_scan_pcm(s);
        if ((TSEL->eng_req % NENGINES) != 13u /* SLICE */)
            set_engine(13u);
        TSEL->p[P_E0] = (int16_t)(SLC_SRC_RAM0 + s);
        ui_message("FORGE -> SLICE");
        return 1;
    }
    if (target == 3u) {
#ifdef ENGI_MOSAIC
        if ((TSEL->eng_req % NENGINES) != ENGI_MOSAIC)
            set_engine(ENGI_MOSAIC);
#endif
        TSEL->p[P_E0] = (int16_t)(MOSAIC_USR1 + s);
        ui_message("FORGE -> MOSAIC");
        return 1;
    }
    return 0;
}

static void fs1_on_forge_done(int rc, uint32_t bytes)
{
    int ok = 0;
    if (rc == FS1_OK && bytes > 0u)
        ok = ul_forge_load_wav_mem(fs1_forge_target, fs1_forge_slot, fs1.buf, bytes, fs1_forge_name);
    if (!ok)
        ui_message(rc == FS1_ENOENT ? "FORGE WAV MISSING" : "FORGE LOAD ERR");
    fs1.ui_ver++;
    ui.force = 1;
}

static int fs1_forge_start_read(uint8_t target, uint8_t slot, const char *rel_name)
{
    uint32_t i = 0u, j = 0u, chunk;
    const char *dir = "/data/samples";
    if (target > 3u || !rel_name || !rel_name[0])
        return FS1_ENOENT;
    for (j = 0u; rel_name[j]; j++) {
        char c = rel_name[j];
        if (c == '/' || c == '\\') return FS1_ENOENT;
        if (c == '.' && rel_name[j + 1u] == '.') return FS1_ENOENT;
    }
    if (fs1_busy())
        return FS1_EBUSY;
    fs1_forge_target = target;
    fs1_forge_slot = (uint8_t)(slot % UL_USR_SMP_SLOTS);
    for (j = 0u; rel_name[j] && j + 1u < sizeof(fs1_forge_name); j++)
        fs1_forge_name[j] = rel_name[j];
    fs1_forge_name[j] = 0;
    for (j = 0u; dir[j] && i + 2u < sizeof(fs1.job_path); j++)
        fs1.job_path[i++] = dir[j];
    fs1.job_path[i++] = '/';
    for (j = 0u; fs1_forge_name[j] && i + 1u < sizeof(fs1.job_path); j++)
        fs1.job_path[i++] = fs1_forge_name[j];
    fs1.job_path[i] = 0;
    fs1.job = FS1_JOB_READ;
    fs1.job_kind = FS1_KIND_SMP;
    fs1.job_len = 0u;
    fs1.job_off = 0u;
    fs1.cb = fs1_on_forge_done;
    chunk = FS1_BUF_CAP > FS1_CHUNK_CAP ? FS1_CHUNK_CAP : FS1_BUF_CAP;
    fs1.req_id = rfm1_fs_request(FS1_OP_READ, fs1.job_path, (int32_t)fs1_str_len(fs1.job_path),
                                 0, fs1.buf, (int32_t)chunk);
    if (fs1.req_id <= 0) {
        int32_t rc = fs1.req_id;
        if (rc == FS1_ENOFOLDER) fs1.available = 0;
        fs1.job = FS1_JOB_NONE;
        fs1.cb = 0;
        return rc;
    }
    return 1;
}

/* v5.49: Load user .wav impulse response from /data/irs/<name> into IT_CONVL UPOLS slot 0..3 */
static uint8_t fs1_ir_slot;
static char fs1_ir_name[48];

static int fs1_parse_wav_mono_f32(const uint8_t *buf, uint32_t len, float *out, uint32_t max_out, uint32_t *out_sr, uint32_t *out_n)
{
    uint32_t pos = 12u, ch = 1u, sr = 44100u, bps = 16u, fmt = 1u, got = 0u;
    if (!buf || len < 44u || memcmp(buf, "RIFF", 4u) != 0 || memcmp(buf + 8u, "WAVE", 4u) != 0)
        return 0;
    while (pos + 8u <= len) {
        uint32_t csz = (uint32_t)buf[pos + 4u] | ((uint32_t)buf[pos + 5u] << 8)
                     | ((uint32_t)buf[pos + 6u] << 16) | ((uint32_t)buf[pos + 7u] << 24);
        const uint8_t *cd = buf + pos + 8u;
        if (pos + 8u + csz > len) csz = len - (pos + 8u);
        if (memcmp(buf + pos, "fmt ", 4u) == 0 && csz >= 16u) {
            fmt = (uint32_t)cd[0] | ((uint32_t)cd[1] << 8);
            ch  = (uint32_t)cd[2] | ((uint32_t)cd[3] << 8);
            sr  = (uint32_t)cd[4] | ((uint32_t)cd[5] << 8) | ((uint32_t)cd[6] << 16) | ((uint32_t)cd[7] << 24);
            bps = (uint32_t)cd[14] | ((uint32_t)cd[15] << 8);
        } else if (memcmp(buf + pos, "data", 4u) == 0 && ch > 0u) {
            uint32_t frame_b = ch * (bps >> 3);
            if (frame_b == 0u) break;
            uint32_t frames = csz / frame_b, i;
            if (frames > max_out) frames = max_out;
            for (i = 0u; i < frames; i++) {
                const uint8_t *fp = cd + i * frame_b;
                float s = 0.0f;
                if (fmt == 1u && bps == 16u) {
                    int16_t v = (int16_t)((uint16_t)fp[0] | ((uint16_t)fp[1] << 8));
                    s = (float)v * (1.0f / 32768.0f);
                } else if (fmt == 1u && bps == 24u) {
                    int32_t v = (int32_t)((uint32_t)fp[0] | ((uint32_t)fp[1] << 8) | ((uint32_t)fp[2] << 16));
                    if (v & 0x800000) v |= (int32_t)0xFF000000u;
                    s = (float)v * (1.0f / 8388608.0f);
                } else if (fmt == 3u && bps == 32u) {
                    float fv = 0.0f;
                    memcpy(&fv, fp, 4u);
                    s = (fv >= -4.0f && fv <= 4.0f) ? fv : 0.0f;
                }
                out[got++] = s;
            }
            break;
        }
        pos += 8u + csz + (csz & 1u);
    }
    if (out_sr) *out_sr = sr ? sr : 44100u;
    if (out_n) *out_n = got;
    return got >= 16u;
}

static void fs1_on_ir_done(int32_t rc, uint32_t len)
{
    if (rc >= 0 && len >= 44u) {
        static float ir_tmp[UL_UPOLS_USR_MAXSMP];
        uint32_t sr = 44100u, cnt = 0u;
        if (fs1_parse_wav_mono_f32(fs1.buf, len, ir_tmp, UL_UPOLS_USR_MAXSMP, &sr, &cnt)) {
            ul_convl_load_usr_ir_pcm(fs1_ir_slot, ir_tmp, cnt, sr, fs1_ir_name);
            ui_message("IR LOADED");
        } else {
            ui_message("IR WAV ERR");
        }
    } else {
        ui_message(rc == FS1_ENOENT ? "IR WAV MISSING" : "IR LOAD ERR");
    }
    fs1.ui_ver++;
    ui.force = 1;
}

static int fs1_ir_start_read(uint8_t slot, const char *rel_name)
{
    uint32_t i = 0u, j = 0u, chunk;
    const char *dir = "/data/irs";
    if (!rel_name || !rel_name[0]) return FS1_ENOENT;
    for (j = 0u; rel_name[j]; j++) {
        char c = rel_name[j];
        if (c == '/' || c == '\\') return FS1_ENOENT;
        if (c == '.' && rel_name[j + 1u] == '.') return FS1_ENOENT;
    }
    if (fs1_busy()) return FS1_EBUSY;
    fs1_ir_slot = (uint8_t)(slot % UL_UPOLS_USR_IRS);
    for (j = 0u; rel_name[j] && j + 1u < sizeof(fs1_ir_name); j++)
        fs1_ir_name[j] = rel_name[j];
    fs1_ir_name[j] = 0;
    for (j = 0u; dir[j] && i + 2u < sizeof(fs1.job_path); j++) fs1.job_path[i++] = dir[j];
    fs1.job_path[i++] = '/';
    for (j = 0u; fs1_ir_name[j] && i + 1u < sizeof(fs1.job_path); j++) fs1.job_path[i++] = fs1_ir_name[j];
    fs1.job_path[i] = 0;
    fs1.job = FS1_JOB_READ;
    fs1.job_kind = FS1_KIND_SMP;
    fs1.job_len = 0u;
    fs1.job_off = 0u;
    fs1.cb = fs1_on_ir_done;
    chunk = FS1_BUF_CAP > FS1_CHUNK_CAP ? FS1_CHUNK_CAP : FS1_BUF_CAP;
    fs1.req_id = rfm1_fs_request(FS1_OP_READ, fs1.job_path, (int32_t)fs1_str_len(fs1.job_path),
                                 0, fs1.buf, (int32_t)chunk);
    if (fs1.req_id <= 0) {
        int32_t rc = fs1.req_id;
        if (rc == FS1_ENOFOLDER) fs1.available = 0;
        fs1.job = FS1_JOB_NONE;
        fs1.cb = 0;
        return rc;
    }
    return 1;
}

static void fs1_sync_tick(void);
static void fs1_gm_sf2_pump_tick(void);

#ifdef UNLEASHED_UL_MULTISAMPLE_H

static int fs1_sfz_start_wav_read(const char *rel_path, fs1_done_fn cb)
{
    uint32_t i = 0u, j = 0u, chunk;
    const char *dir = FS1_DIRS[FS1_KIND_SMP];
    if (fs1_busy()) return FS1_EBUSY;
    while (dir[j] && i + 2u < sizeof(fs1.job_path)) fs1.job_path[i++] = dir[j++];
    fs1.job_path[i++] = '/';
    for (j = 0u; rel_path[j] && i + 1u < sizeof(fs1.job_path); j++) {
        char c = rel_path[j];
        if (c == '\\') c = '/';
        if (c == '.' && rel_path[j + 1u] == '.') continue;
        if (j == 0u && c == '/') continue;
        fs1.job_path[i++] = c;
    }
    fs1.job_path[i] = 0;
    fs1.job = FS1_JOB_READ;
    fs1.job_kind = FS1_KIND_SMP;
    fs1.job_off = 0;
    fs1.cb = cb;
    chunk = FS1_BUF_CAP > FS1_CHUNK_CAP ? FS1_CHUNK_CAP : FS1_BUF_CAP;
    fs1.req_id = rfm1_fs_request(FS1_OP_READ, fs1.job_path, (int32_t)fs1_str_len(fs1.job_path),
                                 0, fs1.buf, (int32_t)chunk);
    if (fs1.req_id <= 0) {
        int32_t rc = fs1.req_id;
        if (rc == FS1_ENOFOLDER) fs1.available = 0;
        fs1.job = FS1_JOB_NONE;
        if (cb) cb(rc, 0);
        return rc;
    }
    return 1;
}

static void fs1_on_sfz_wav_done(int rc, uint32_t bytes)
{
    if (rc == FS1_OK && bytes > 0u && fs1_sfz_pump_idx < ul_sfz_zone_count()) {
        (void)ul_sfz_load_wav_memory((uint32_t)fs1_sfz_pump_idx, fs1.buf, bytes);
        fs1.ui_ver++;
        ui.force = 1;
    }
    fs1_sfz_pump_idx++;
    if (fs1_sfz_pump_idx >= ul_sfz_zone_count())
        fs1_sfz_pump_active = 0u;
}

static void fs1_sfz_pump_tick(void)
{
    if (!fs1_sfz_pump_active || fs1_busy()) return;
    while (fs1_sfz_pump_idx < ul_sfz_zone_count()) {
        const ul_sfz_zone_t *z = &ul_sfz_bank.zones[fs1_sfz_pump_idx];
        if (!z->loaded && z->sample[0]) {
            if (fs1_sfz_start_wav_read(z->sample, fs1_on_sfz_wav_done) > 0)
                return;
        }
        fs1_sfz_pump_idx++;
    }
    fs1_sfz_pump_active = 0u;
}
#endif

static void ul_mlib_sync_from_fs1(void);

static void fs1_poll_tick(void)
{
    int32_t chg = rfm1_fs_changed();
    int32_t r;
    if (chg != fs1.last_changed) {
        fs1.last_changed = chg;
        fs1_invalidate_all();
        fs1.prst_files_n = 0;
        if (!fs1.available && !fs1_busy())
            (void)fs1_start_mkdir(0);
        else if (fs1.available)
            fs1_sync_start(0);
    }
    if (!fs1_busy()) {
        if (fs1.ready && fs1.available) {
            uint32_t s;
            for (s = 0u; s < UL_USR_SMP_SLOTS; s++) {
                if (!ul_usr_pend[s].active) continue;
                ul_usr_proj_t cfg = ul_usr_pend[s];
                ul_usr_pend[s].active = 0u;
                if (cfg.name[0]) {
                    if (ul_usr_meta[s].loaded && strcmp(ul_usr_meta[s].name, cfg.name) == 0) {
                        if (cfg.root16 > 0) ul_usr_meta[s].root16 = cfg.root16;
                        if (cfg.loop_on && cfg.loop_e > cfg.loop_s + 16u && cfg.loop_e <= ul_usr_meta[s].len) {
                            ul_usr_meta[s].loop_s  = cfg.loop_s;
                            ul_usr_meta[s].loop_e  = cfg.loop_e;
                            ul_usr_meta[s].loop_on = 1u;
                        }
                    } else {
                        ul_usr_auto_slot = (uint8_t)s;
                        ul_usr_auto_cfg = cfg;
                        (void)fs1_start_read(FS1_KIND_SMP, cfg.name, fs1_on_auto_smp_done);
                        break;
                    }
                }
            }
            if (!fs1_busy() && fs1.sync_active)
                fs1_sync_tick();
#ifdef UNLEASHED_UL_MULTISAMPLE_H
            if (!fs1_busy() && ul_sf2_auto_req.active && ul_sf2_auto_req.file[0]) {
                uint32_t j;
                ul_sf2_auto_req.active = 0u;
                fs1_auto_sf2_preset = ul_sf2_auto_req.preset_idx;
                fs1_auto_sf2_retry = 0u;
                for (j = 0u; j + 1u < UL_SFZ_PATH_LEN && ul_sf2_auto_req.file[j]; j++)
                    fs1_auto_sf2_name[j] = ul_sf2_auto_req.file[j];
                fs1_auto_sf2_name[j] = 0;
                (void)fs1_start_read(FS1_KIND_SMP, fs1_auto_sf2_name, fs1_on_auto_sf2_done);
            }
            if (!fs1_busy() && fs1_sfz_pump_active)
                fs1_sfz_pump_tick();
            if (!fs1_busy())
                fs1_gm_sf2_pump_tick();
#endif
            if (!fs1_busy() && ul_voc_auto_req.active && ul_voc_auto_req.file[0]) {
                char vnm[24];
                str_cpy(vnm, ul_voc_auto_req.file, sizeof vnm);
                ul_voc_auto_req.active = 0u;
                (void)fs1_voc_start_read(vnm);
            }
        }
        return;
    }
    if (fs1.req_id <= 0)
        return;
    r = rfm1_fs_poll(fs1.req_id);
    if (r == FS1_PENDING)
        return;
    fs1.last_rc = r;
    fs1.req_id = 0;
    if (fs1.job == FS1_JOB_MKDIR) {
        if (r == FS1_ENOFOLDER) {
            fs1.available = 0;
            fs1.ready = 1;
            fs1.job = FS1_JOB_NONE;
            fs1.pend_op = 0;
        } else {
            /* FS1_OK or already-exists (EIO/EACCES): proceed to next subdir */
            (void)fs1_start_mkdir((uint32_t)fs1.mkdir_step + 1u);
        }
        return;
    }
    if (fs1.job == FS1_JOB_LIST) {
        if (r <= 0) {
            if (fs1.job_kind == FS1_KIND_SMP && !fs1.smp_list_sf2 && fs1.count[FS1_KIND_SMP] < FS1_MAX_FILES) {
                fs1.smp_list_sf2 = 1u;
                fs1.list_off = 0u;
                fs1.req_id = rfm1_fs_request(FS1_OP_LIST, FS1_SOUNDFONTS_DIR,
                                             (int32_t)fs1_str_len(FS1_SOUNDFONTS_DIR),
                                             0, fs1.list_buf, (int32_t)sizeof fs1.list_buf);
                if (fs1.req_id > 0)
                    return;
            }
            fs1.scanned[fs1.job_kind] = 1;
            fs1.job = FS1_JOB_NONE;
            if (fs1.cursor[fs1.job_kind] >= fs1.count[fs1.job_kind] && fs1.count[fs1.job_kind] > 0)
                fs1.cursor[fs1.job_kind] = (uint16_t)(fs1.count[fs1.job_kind] - 1u);
            if (fs1.job_kind == FS1_KIND_MIDI) {
                ul_mlib_sync_from_fs1();
                fs1.ui_ver++;
                ui.force = 1;
            }
        } else {
            fs1_parse_list_chunk(fs1.job_kind, (uint32_t)r);
            fs1.list_off += (uint32_t)r;
            if (fs1.count[fs1.job_kind] >= FS1_MAX_FILES) {
                fs1.scanned[fs1.job_kind] = 1;
                fs1.job = FS1_JOB_NONE;
                if (fs1.job_kind == FS1_KIND_MIDI) {
                    ul_mlib_sync_from_fs1();
                    fs1.ui_ver++;
                    ui.force = 1;
                }
            } else {
                const char *dir = (fs1.job_kind == FS1_KIND_SMP && fs1.smp_list_sf2)
                                ? FS1_SOUNDFONTS_DIR : FS1_DIRS[fs1.job_kind];
                fs1.req_id = rfm1_fs_request(FS1_OP_LIST, dir, (int32_t)fs1_str_len(dir),
                                             (int64_t)fs1.list_off, fs1.list_buf, (int32_t)sizeof fs1.list_buf);
                if (fs1.req_id <= 0) {
                    fs1.scanned[fs1.job_kind] = 1;
                    fs1.job = FS1_JOB_NONE;
                    if (fs1.job_kind == FS1_KIND_MIDI) {
                        ul_mlib_sync_from_fs1();
                        fs1.ui_ver++;
                        ui.force = 1;
                    }
                }
            }
        }
        return;
    }
    if (fs1.job == FS1_JOB_READ) {
        fs1_done_fn cb = fs1.cb;
        if (r > 0) {
            uint32_t add = (uint32_t)r;
            if (fs1.job_off + add > FS1_BUF_CAP)
                add = FS1_BUF_CAP - fs1.job_off;
            fs1.job_off += add;
            if (fs1.job_off < FS1_BUF_CAP) {
                uint32_t rem = FS1_BUF_CAP - fs1.job_off;
                uint32_t chunk = rem > FS1_CHUNK_CAP ? FS1_CHUNK_CAP : rem;
                fs1.req_id = rfm1_fs_request(FS1_OP_READ, fs1.job_path, (int32_t)fs1_str_len(fs1.job_path),
                                             (int64_t)fs1.job_off, fs1.buf + fs1.job_off, (int32_t)chunk);
                if (fs1.req_id > 0)
                    return;
            }
        }
        fs1.job = FS1_JOB_NONE;
        fs1.cb = 0;
        if (cb)
            cb(r < 0 ? r : FS1_OK, fs1.job_off);
        return;
    }
    if (fs1.job == FS1_JOB_WRITE) {
        fs1_done_fn cb = fs1.cb;
        if (r > 0 && fs1.job_off + (uint32_t)r < fs1.job_len) {
            fs1.job_off += (uint32_t)r;
            uint32_t rem = fs1.job_len - fs1.job_off;
            uint32_t chunk = rem > FS1_CHUNK_CAP ? FS1_CHUNK_CAP : rem;
            fs1.req_id = rfm1_fs_request(FS1_OP_WRITE, fs1.job_path, (int32_t)fs1_str_len(fs1.job_path),
                                         (int64_t)fs1.job_off, fs1.buf + fs1.job_off, (int32_t)chunk);
            if (fs1.req_id > 0)
                return;
        }
        if (r >= 0) {
            fs1.scanned[fs1.job_kind] = 0;
            fs1.ui_ver++;
        }
        fs1.job = FS1_JOB_NONE;
        fs1.cb = 0;
        if (cb)
            cb(r < 0 ? r : FS1_OK, r > 0 ? fs1.job_off + (uint32_t)r : fs1.job_off);
        return;
    }
    if (fs1.job == FS1_JOB_DELETE) {
        fs1_done_fn cb = fs1.cb;
        if (r >= 0) {
            fs1.scanned[fs1.job_kind] = 0;
            fs1.ui_ver++;
        }
        fs1.job = FS1_JOB_NONE;
        fs1.cb = 0;
        if (cb)
            cb(r < 0 ? r : FS1_OK, 0u);
        return;
    }
    fs1.ui_ver++;
}

/* ---------------- Binary Pattern (.fpt) & Song (.fsg) serializers -------- */
#define FPT_MAGIC 0x31545046u /* "FPT1" */
#define FSG_MAGIC 0x31475346u /* "FSG1" */

static int (*fs1_p600_load_fn)(const uint8_t *buf, uint32_t len);
static uint32_t (*fs1_p600_export_fn)(uint8_t *buf, uint32_t cap);

static inline void fs1_wr16(uint8_t *b, uint16_t v) { memcpy(b, &v, 2); }
static inline uint16_t fs1_rd16(const uint8_t *b) { uint16_t v; memcpy(&v, b, 2); return v; }
static inline void fs1_wr32(uint8_t *b, uint32_t v) { memcpy(b, &v, 4); }
static inline uint32_t fs1_rd32(const uint8_t *b) { uint32_t v; memcpy(&v, b, 4); return v; }

static uint32_t fs1_pack_pattern(uint8_t *dst, uint32_t cap, const track_t *t)
{
    uint32_t k = trk_index(t), i, used = 0, mc = 0, pos = 0, crc;
    for (i = 0; i < NSTEP; i++)
        if (!proj_step_is_empty(&t->step[i]))
            used++;
    for (i = 0; i < motion.count; i++)
        if (MOTION_TRK(&motion.event[i]) == k)
            mc++;
    /* v2 format: stores P_SGATE + sk_step[k][si] (fine nudge64, per-note ties, flam) per used step */
    if (24u + used * 13u + mc * 6u + 4u > cap)
        return 0;
    fs1_wr32(dst + 0, FPT_MAGIC);
    fs1_wr16(dst + 4, 2u);
    fs1_wr16(dst + 6, (uint16_t)used);
    fs1_wr16(dst + 8, (uint16_t)t->p[P_SLEN]);
    fs1_wr16(dst + 10, (uint16_t)t->p[P_SDIV]);
    fs1_wr16(dst + 12, (uint16_t)t->p[P_SQNT]);
    fs1_wr16(dst + 14, (uint16_t)t->p[P_SSWING]);
    dst[16] = t->eng_req;
    dst[17] = (uint8_t)clamp(t->p[P_SGATE], 0, 127);
    fs1_wr16(dst + 18, (uint16_t)mc);
    pos = 20u;
    for (i = 0; i < NSTEP; i++) {
        if (proj_step_is_empty(&t->step[i]))
            continue;
        fs1_wr16(dst + pos, (uint16_t)i);
        pos += 2u;
        pos += proj_step_pack(dst + pos, &t->step[i]);
        fs1_wr16(dst + pos, sk_step[k][i]);
        pos += 2u;
    }
    for (i = 0; i < motion.count; i++) {
        const motion_event_t *e = &motion.event[i];
        if (MOTION_TRK(e) != k)
            continue;
        fs1_wr16(dst + pos + 0, (uint16_t)MOTION_STEP(e));
        fs1_wr16(dst + pos + 2, e->param);
        fs1_wr16(dst + pos + 4, (uint16_t)e->value);
        pos += 6u;
    }
    crc = proj_hash(dst, pos);
    fs1_wr32(dst + pos, crc);
    return pos + 4u;
}

static int fs1_unpack_pattern(const uint8_t *src, uint32_t len, track_t *t)
{
    uint32_t i, used, mc, ver, stride, pos = 20u, f, k = trk_index(t);
    if (len < 24u || fs1_rd32(src) != FPT_MAGIC)
        return 0;
    ver = fs1_rd16(src + 4);
    if (ver != 1u && ver != 2u)
        return 0;
    stride = (ver == 2u) ? 13u : 11u;
    used = fs1_rd16(src + 6);
    mc = fs1_rd16(src + 18);
    if (20u + used * stride + mc * 6u + 4u > len)
        return 0;
    if (fs1_rd32(src + 20u + used * stride + mc * 6u) != proj_hash(src, 20u + used * stride + mc * 6u))
        return 0;
    load_begin(t, UNDO_PAT);
    track_defaults_steps(t);
    t->p[P_SLEN] = (int16_t)clamp((int16_t)fs1_rd16(src + 8), 1, NSTEP);
    t->p[P_SDIV] = (int16_t)param_fit(&TP[P_SDIV], (int16_t)fs1_rd16(src + 10));
    t->p[P_SQNT] = (int16_t)param_fit(&TP[P_SQNT], (int16_t)fs1_rd16(src + 12));
    t->p[P_SSWING] = (int16_t)param_fit(&TP[P_SSWING], (int16_t)fs1_rd16(src + 14));
    if (ver == 2u)
        t->p[P_SGATE] = (int16_t)param_fit(&TP[P_SGATE], (int16_t)src[17]);
    for (i = 0; i < used; i++) {
        uint16_t si = fs1_rd16(src + pos);
        pos += 2u;
        if (si < NSTEP)
            (void)proj_step_unpack(&t->step[si], src + pos);
        pos += 9u;
        if (ver == 2u) {
            uint16_t ext = fs1_rd16(src + pos);
            if (si < NSTEP) sk_step[k][si] = ext;
            pos += 2u;
        }
    }
    f = motion_guard();
    motion_clear(t);
    for (i = 0; i < mc; i++) {
        uint16_t st = fs1_rd16(src + pos + 0);
        uint16_t prm = fs1_rd16(src + pos + 2);
        int16_t val = (int16_t)fs1_rd16(src + pos + 4);
        pos += 6u;
        if (st < NSTEP && motion.count < MOTION_MAX)
            (void)motion_put(t, st, prm & (uint16_t)~MOTION_LOCK, val, prm & MOTION_LOCK);
    }
    motion_unguard(f);
    load_end(t);
    cursor_fix();
    return 1;
}

static uint32_t fs1_pack_song(uint8_t *dst, uint32_t cap)
{
    uint32_t n = chain_config.count <= CHAIN_ROWS ? chain_config.count : CHAIN_ROWS;
    uint32_t bytes = 8u + n * (uint32_t)sizeof(chain_row_t), crc;
    if (bytes + 4u > cap)
        return 0;
    fs1_wr32(dst + 0, FSG_MAGIC);
    fs1_wr16(dst + 4, 1u);
    fs1_wr16(dst + 6, (uint16_t)n);
    if (n)
        memcpy(dst + 8, chain_config.row, n * sizeof(chain_row_t));
    crc = proj_hash(dst, bytes);
    fs1_wr32(dst + bytes, crc);
    return bytes + 4u;
}

static int fs1_unpack_song(const uint8_t *src, uint32_t len)
{
    uint32_t n;
    chain_config_t c;
    if (len < 12u || fs1_rd32(src) != FSG_MAGIC || fs1_rd16(src + 4) != 1u)
        return 0;
    n = fs1_rd16(src + 6);
    if (n > CHAIN_ROWS || 8u + n * (uint32_t)sizeof(chain_row_t) + 4u > len)
        return 0;
    if (fs1_rd32(src + 8u + n * (uint32_t)sizeof(chain_row_t)) != proj_hash(src, 8u + n * (uint32_t)sizeof(chain_row_t)))
        return 0;
    if (chain_busy())
        return 0;
    chain_defaults(&c);
    c.count = (uint8_t)n;
    if (n)
        memcpy(c.row, src + 8, n * sizeof(chain_row_t));
    if (!chain_valid(&c))
        return 0;
    chain_config = c;
    ui.song_row = 0;
    return 1;
}

#include "ul_midi_file.c"
#include "ul_gm_bus.c"
#include "ul_midi_linear.c"
#include "ul_midi_lib.c"

static void ul_lmid_host_note_on(uint8_t dst_mode, uint8_t dst_idx, uint8_t ch, uint8_t note, uint8_t vel)
{
    if (dst_mode == UL_LMID_DST_TRK) {
        trk_note_on(&trk[dst_idx % NTRK], note, vel);
    } else if (dst_mode == UL_LMID_DST_GM) {
        uint8_t gch = ch & 15u;
        ul_gm_bus_ensure_init();
        ul_gm_bus.bus_enabled = 1u;
        ul_gm_bus.ch_mode[gch] = UL_GM_MODE_BUS;
        ul_gm_bus_note_on(gch, note, vel);
    }
}

static uint8_t ul_lmid_sus_on[16];
static uint8_t ul_lmid_sus_held[16][128];

static void ul_lmid_sustain_flush_ch(uint8_t dst_mode, uint8_t dst_idx, uint8_t ch)
{
    uint32_t slot = (dst_mode == UL_LMID_DST_TRK) ? (dst_idx % NTRK) : (8u + (ch & 7u));
    if (slot >= 16u || !ul_lmid_sus_on[slot]) return;
    ul_lmid_sus_on[slot] = 0u;
    for (uint32_t nt = 0u; nt < 128u; nt++) {
        if (ul_lmid_sus_held[slot][nt]) {
            ul_lmid_sus_held[slot][nt] = 0u;
            if (dst_mode == UL_LMID_DST_TRK) trk_note_off(&trk[dst_idx % NTRK], (uint8_t)nt);
            else if (dst_mode == UL_LMID_DST_GM) ul_gm_bus_note_off(ch & 15u, (uint8_t)nt);
        }
    }
}

static void ul_lmid_host_note_off(uint8_t dst_mode, uint8_t dst_idx, uint8_t ch, uint8_t note)
{
    uint32_t slot = (dst_mode == UL_LMID_DST_TRK) ? (dst_idx % NTRK) : (8u + (ch & 7u));
    if (slot < 16u && note < 128u && ul_lmid_sus_on[slot]) {
        ul_lmid_sus_held[slot][note] = 1u;
        return;
    }
    if (dst_mode == UL_LMID_DST_TRK) {
        trk_note_off(&trk[dst_idx % NTRK], note);
    } else if (dst_mode == UL_LMID_DST_GM) {
        ul_gm_bus_note_off(ch & 15u, note);
    }
}

static void ul_lmid_host_cc(uint8_t dst_mode, uint8_t dst_idx, uint8_t ch, uint8_t cc, uint8_t val)
{
    uint8_t v7 = val & 127u;
    if (cc == 64u) {
        uint32_t slot = (dst_mode == UL_LMID_DST_TRK) ? (dst_idx % NTRK) : (8u + (ch & 7u));
        if (v7 >= 64u) {
            if (slot < 16u) ul_lmid_sus_on[slot] = 1u;
        } else {
            ul_lmid_sustain_flush_ch(dst_mode, dst_idx, ch);
        }
    }
    if (dst_mode == UL_LMID_DST_TRK) {
        uint32_t ti = dst_idx % NTRK;
        track_t *t = &trk[ti];
        if (cc == 1u) {
            t->mw = v7;
            mod_midi(t, 0xB0u, 1u, v7);
        } else if (cc == 7u) {
            t->p[P_LEVEL] = (int16_t)v7;
        } else if (cc == 10u) {
            t->p[P_PAN] = (int16_t)clamp((int32_t)v7 - 64, -64, 63);
        } else if (cc == 11u) {
            t->ex_off = (uint8_t)(127u - (v7 & 0x7Fu));
        } else {
            mod_midi(t, 0xB0u, cc, v7);
        }
    } else if (dst_mode == UL_LMID_DST_GM) {
        uint8_t gch = ch & 15u;
        ul_gm_bus_ensure_init();
        if (cc == 1u)
            ul_gm_bus.ch_mod[gch] = v7;
        else if (cc == 7u)
            ul_gm_bus.ch_vol[gch] = v7;
        else if (cc == 10u)
            ul_gm_bus.ch_pan[gch] = (int8_t)clamp((int32_t)v7 - 64, -63, 63);
        else if (cc == 11u)
            ul_gm_bus.ch_expr[gch] = v7;
    }
}

static void ul_lmid_host_pitch_bend(uint8_t dst_mode, uint8_t dst_idx, uint8_t ch, uint16_t val14)
{
    (void)ch;
    if (dst_mode == UL_LMID_DST_TRK) {
        uint32_t ti = dst_idx % NTRK;
        if (!drum_track(&trk[ti])) {
            int32_t s = clamp((int32_t)val14 - 8192, -8192, 8191);
            midi_bend_target[ti] = (s * 512) / (s < 0 ? 8192 : 8191);
        }
    }
}

static void ul_lmid_host_aftertouch(uint8_t dst_mode, uint8_t dst_idx, uint8_t ch, uint8_t pressure)
{
    (void)ch;
    if (dst_mode == UL_LMID_DST_TRK) {
        uint32_t ti = dst_idx % NTRK;
        trk[ti].at = pressure & 127u;
        mod_midi(&trk[ti], 0xD0u, pressure & 127u, 0u);
    }
}

static void ul_lmid_host_poly_at(uint8_t dst_mode, uint8_t dst_idx, uint8_t ch, uint8_t note, uint8_t pressure)
{
    (void)note;
    ul_lmid_host_aftertouch(dst_mode, dst_idx, ch, pressure);
}

static void ul_lmid_host_program(uint8_t dst_mode, uint8_t dst_idx, uint8_t ch, uint8_t prog)
{
    (void)dst_idx;
    if (dst_mode == UL_LMID_DST_GM) {
        uint8_t gch = ch & 15u;
        ul_gm_bus_ensure_init();
        ul_gm_bus.bus_enabled = 1u;
        ul_gm_bus.ch_mode[gch] = UL_GM_MODE_BUS;
        ul_gm_bus.ch_prog[gch] = prog & 127u;
    }
}

static const ul_lmid_sink_t ul_lmid_host_sink = {
    ul_lmid_host_note_on,
    ul_lmid_host_note_off,
    ul_lmid_host_cc,
    ul_lmid_host_pitch_bend,
    ul_lmid_host_aftertouch,
    ul_lmid_host_poly_at,
    ul_lmid_host_program
};

static void ul_lmid_host_step_apply(uint32_t dst_trk, const step_t *steps, uint16_t slen, uint16_t nnotes, uint32_t quant_div)
{
    uint32_t ti = dst_trk % NTRK, i, len;
    track_t *t = &trk[ti];
    (void)nnotes;
    if (!steps || slen == 0u)
        return;
    /* v5.55 fix: map qdiv enum (0=1/4, 1=1/8, 2=1/16, 3=1/32) OR raw denominator (4/8/16/32) onto P_SDIV */
    if (quant_div <= 3u) t->p[P_SDIV] = (int16_t)quant_div;
    else if (quant_div == 4u) t->p[P_SDIV] = 0;
    else if (quant_div == 8u) t->p[P_SDIV] = 1;
    else if (quant_div == 16u) t->p[P_SDIV] = 2;
    else if (quant_div == 32u) t->p[P_SDIV] = 3;
    len = slen > NSTEP ? NSTEP : (uint32_t)slen;
    load_begin(t, UNDO_PAT);
    for (i = 0u; i < NSTEP; i++) {
        if (i < len) {
            t->step[i] = steps[i];
        } else {
            memset(&t->step[i], 0, sizeof(step_t));
            t->step[i].time = ST_REST;
        }
        sk_step[ti][i] = 0u;
    }
    t->p[P_SLEN] = (int16_t)len;
    t->seq_active = 1u;
    ui.force = 1;
    load_end(t);
}

static void ul_lmid_host_tick(uint32_t nsamp)
{
    if (!ul_lmid.loaded || ul_lmid.state != UL_LMID_PLAYING)
        return;
    ul_lmid_process_block(FS, nsamp, &ul_lmid_host_sink);
}

static void ul_lmid_host_ensure_bound(void)
{
    ul_lmid_set_sink(&ul_lmid_host_sink);
    ul_lmid_set_step_apply_cb(ul_lmid_host_step_apply);
    fx_lmid_tick_fn = ul_lmid_host_tick;
}

#ifdef UNLEASHED_UL_MULTISAMPLE_H
static uint8_t fs1_gm_cur_ch __attribute__((section(".pool")));

static void fs1_on_gm_sf2_done(int rc, uint32_t bytes)
{
    if (ul_gm_bus.fs1_load_state == 1u) {
        if (rc == FS1_OK && bytes > 0u) {
            uint8_t progs[UL_GM_CH];
            uint32_t np = 0u, c;
            int need_drums = (ul_gm_bus.ch_mode[9] == UL_GM_MODE_BUS);
            for (c = 0u; c < UL_GM_CH; c++) {
                if (c == 9u || ul_gm_bus.ch_mode[c] != UL_GM_MODE_BUS) continue;
                uint8_t p = ul_gm_bus.ch_prog[c] & 0x7Fu;
                int dup = 0;
                for (uint32_t k = 0u; k < np; k++)
                    if (progs[k] == p) { dup = 1; break; }
                if (!dup && np < UL_GM_CH) progs[np++] = p;
            }
            (void)ul_gm_bank_load_sf2_from_memory(fs1.buf, bytes, progs, np, need_drums, UL_GM_SRC_SF2_GM);
        }
        ul_gm_bus.fs1_load_state = 2u;
        ul_gm_bus.fs1_dp_idx     = 0u;
    } else if (ul_gm_bus.fs1_load_state == 2u) {
        if (rc == FS1_OK && bytes > 0u && fs1_gm_cur_ch < UL_GM_CH) {
            uint8_t p = ul_gm_bus.ch_prog[fs1_gm_cur_ch] & 0x7Fu;
            (void)ul_gm_bank_load_sf2_single(fs1.buf, bytes, p, 0u, 0, UL_GM_SRC_DATAPACK2);
        }
        ul_gm_bus.fs1_dp_idx++;
        if (ul_gm_bus.fs1_dp_idx >= UL_GM_CH)
            ul_gm_bus.fs1_load_state = 3u;
    }
    fs1.ui_ver++;
}

static void fs1_gm_sf2_pump_tick(void)
{
    if (!ul_gm_bus.bus_enabled)
        return;
    if (ul_gm_bus.fs1_load_state == 1u) {
        if (fs1_start_read(FS1_KIND_SMP, "gm_default.sf2", fs1_on_gm_sf2_done) <= 0)
            ul_gm_bus.fs1_load_state = 2u;
        return;
    }
    if (ul_gm_bus.fs1_load_state == 2u) {
        while (ul_gm_bus.fs1_dp_idx < UL_GM_CH) {
            uint32_t c = ul_gm_bus.fs1_dp_idx;
            if (c != 9u && ul_gm_bus.ch_mode[c] == UL_GM_MODE_BUS && !ul_gm_bus.fs1_dp_tried[c]) {
                uint8_t p = ul_gm_bus.ch_prog[c] & 0x7Fu;
                uint8_t sl = ul_gm_bank.prog_to_slot[p];
                int need = (sl >= UL_GM_MAX_PROGS ||
                            ul_gm_bank.slots[sl].source_kind == UL_GM_SRC_NONE ||
                            ul_gm_bank.slots[sl].source_kind == UL_GM_SRC_FALLBACK);
                ul_gm_bus.fs1_dp_tried[c] = 1u;
                if (need) {
                    const char *fn = ul_gm_datapack_sf2_for_prog(p);
                    fs1_gm_cur_ch = (uint8_t)c;
                    if (fn && fs1_start_read(FS1_KIND_SMP, fn, fs1_on_gm_sf2_done) > 0)
                        return;
                }
            }
            ul_gm_bus.fs1_dp_idx++;
        }
        ul_gm_bus.fs1_load_state = 3u;
    }
}
#else
static void fs1_gm_sf2_pump_tick(void) {}
#endif

/* ----------------------- High-level UI / SysEx ops ----------------------- */
static void fs1_on_write_done(int rc, uint32_t bytes)
{
    (void)bytes;
    if (rc == FS1_OK) {
        fs1.ui_ver++;
        ui_message("FILE SAVED");
        (void)fs1_start_list(fs1.job_kind);
    } else {
        ui_message(rc == FS1_ENOFOLDER ? "NO /data FOLDER" : "DISK SAVE ERROR");
    }
    ui.force = 1;
}

static void fs1_on_delete_done(int rc, uint32_t bytes)
{
    (void)bytes;
    if (rc == FS1_OK) {
        fs1.ui_ver++;
        ui_message("FILE DELETED");
        (void)fs1_start_list(fs1.job_kind);
    } else {
        ui_message("DELETE ERROR");
    }
    ui.force = 1;
}

static int ul_ulp1_apply(track_t *t, const ul_ulp1_rec_t *r)
{
    uint32_t ti = trk_index(t), ei, i;
    ul_duell_trk_t *d;
    ul_dual_trk_t *du;
    if (!r || memcmp(r->magic, "ULP1", 4u) != 0 || r->engine >= NENGINES)
        return 0;
    ei = ul_engine_resolve_alias(r->engine);
    set_engine_of(t, ei);
    load_begin(t, UNDO_SOUND);
    ul_showcase_clear(ti);
    for (i = 0; i < 8u; i++)
        t->p[P_E0 + i] = (int16_t)param_fit(&ENGINES[ei]->edit[i], r->e[i]);
    t->p[P_VOICE]  = (r->flags & 1u) ? V_MONO : V_POLY;
    t->p[P_ED_FLT] = (int16_t)clamp(r->fenv, 0, 127);
    t->p[P_ATK]   = (int16_t)clamp(r->env[0], 0, 127);
    t->p[P_DEC]   = (int16_t)clamp(r->env[1], 0, 127);
    t->p[P_SUS]   = (int16_t)clamp(r->env[2], 0, 127);
    t->p[P_REL]   = (int16_t)clamp(r->env[3], 0, 127);
    t->p[P_DIST]  = (int16_t)clamp(r->fx_send[0], 0, 127);
    t->p[P_CHOR]  = (int16_t)clamp(r->fx_send[1], 0, 127);
    t->p[P_DLY]   = (int16_t)clamp(r->fx_send[2], 0, 127);
    t->p[P_REV]   = (int16_t)clamp(r->fx_send[3], 0, 127);
    t->p[P_ITYPE] = (int16_t)(r->ins1[0] < IT_N ? r->ins1[0] : 0u);
    t->p[P_IA]    = (int16_t)clamp(r->ins1[1], 0, 127);
    t->p[P_IB]    = (int16_t)clamp(r->ins1[2], 0, 127);
    t->p[P_IC]    = (int16_t)clamp(r->ins1[3], 0, 127);
    t->p[P_IMIX]  = (int16_t)clamp(r->ins1[4], 0, 127);
    ul_ext.ins2[ti].type = r->ins2[0] < IT_N ? r->ins2[0] : 0u;
    ul_ext.ins2[ti].a    = (uint8_t)clamp(r->ins2[1], 0, 127);
    ul_ext.ins2[ti].b    = (uint8_t)clamp(r->ins2[2], 0, 127);
    ul_ext.ins2[ti].c    = (uint8_t)clamp(r->ins2[3], 0, 127);
    ul_ext.ins2[ti].mix  = (uint8_t)clamp(r->ins2[4], 0, 127);
    ul_ins3[ti].type     = r->ins3[0] < IT_N ? r->ins3[0] : 0u;
    ul_ins3[ti].a        = (uint8_t)clamp(r->ins3[1], 0, 127);
    ul_ins3[ti].b        = (uint8_t)clamp(r->ins3[2], 0, 127);
    ul_ins3[ti].c        = (uint8_t)clamp(r->ins3[3], 0, 127);
    ul_ins3[ti].mix      = (uint8_t)clamp(r->ins3[4], 0, 127);
    d = &ul_ext.duell[ti];
    d->f2_type  = r->f2_type < F2_N ? r->f2_type : 0u;
    duell_f2_cut_set(d, r->f2_cut);
    d->f2_res   = (uint8_t)clamp(r->f2_res, 0, 127);
    d->f2_drv   = (uint8_t)clamp(r->f2_drv, 0, 127);
    d->f2_env   = (int8_t)clamp((int32_t)r->f2_env, 0, 127);
    d->sub_lvl  = (uint8_t)clamp(r->sub_lvl, 0, 127);
    d->sub_oct  = r->sub_oct & 3u;
    d->drift    = (uint8_t)clamp(r->drift, 0, 127);
    d->trim_off = (int8_t)clamp((int32_t)r->trim_off, -64, 63);
    ul_ar_cfg[ti].fold_type = r->fold_type < AR_SHP_N ? r->fold_type : 0u;
    ul_ar_cfg[ti].fold_amt  = (uint8_t)clamp(r->fold_amt, 0, 127);
    du = &ul_dual_cfg[ti];
    du->eng   = r->du_eng < DU_ENG_N ? r->du_eng : 0u;
    du->topo  = r->du_topo;
    du->mix   = (uint8_t)clamp(r->du_mix, 0, 127);
    du->shape = (uint8_t)clamp(r->du_shape, 0, 127);
    du->xmod  = (uint8_t)clamp(r->du_xmod, 0, 127);
    if (r->rsv[0] & 0x80u) {
        ul_arp_cfg[ti].pat_src   = (uint8_t)(r->rsv[0] & 0x7Fu);
        ul_arp_cfg[ti].root_mode = (uint8_t)(r->rsv[1] % ARPR_N);
        ul_arp_cfg[ti].step_off  = (int8_t)clamp((int32_t)(int8_t)r->rsv[2], -16, 16);
        ul_arp_cfg[ti].entropy   = (uint8_t)clamp(r->rsv[3], 0, 100);
        ul_arp_cfg[ti].seq_flags = (uint8_t)(r->rsv[4] & 3u);
    }
    t->user = 0;
    trk_init_flag[ti] = 0u;
    trk_ext_lib[ti] = 0u;
    load_end(t);
    ui.force = 1;
    return 1;
}

static uint32_t ul_ulp1_pack(const track_t *t, const char *name, ul_ulp1_rec_t *r)
{
    uint32_t ti = trk_index(t), i;
    const ul_duell_trk_t *d = &ul_ext.duell[ti];
    const ul_dual_trk_t *du = &ul_dual_cfg[ti];
    memset(r, 0, sizeof *r);
    memcpy(r->magic, "ULP1", 4u);
    r->engine   = (uint8_t)(t->eng_req % NENGINES);
    r->flags    = (uint8_t)((t->p[P_VOICE] == V_MONO ? 1u : 0u) | ((track_cat(t) & 15u) << 1));
    r->fenv     = (uint8_t)clamp(t->p[P_ED_FLT], 0, 127);
    r->trim_off = d->trim_off;
    for (i = 0; i < 8u; i++)
        r->e[i] = t->p[P_E0 + i];
    r->env[0]     = (uint8_t)clamp(t->p[P_ATK], 0, 127);
    r->env[1]     = (uint8_t)clamp(t->p[P_DEC], 0, 127);
    r->env[2]     = (uint8_t)clamp(t->p[P_SUS], 0, 127);
    r->env[3]     = (uint8_t)clamp(t->p[P_REL], 0, 127);
    r->fx_send[0] = (uint8_t)clamp(t->p[P_DIST], 0, 127);
    r->fx_send[1] = (uint8_t)clamp(t->p[P_CHOR], 0, 127);
    r->fx_send[2] = (uint8_t)clamp(t->p[P_DLY], 0, 127);
    r->fx_send[3] = (uint8_t)clamp(t->p[P_REV], 0, 127);
    r->f2_type    = d->f2_type;
    r->f2_cut     = (uint8_t)duell_f2_cut_get(d);
    r->f2_res     = d->f2_res;
    r->f2_drv     = d->f2_drv;
    r->f2_env     = (uint8_t)clamp(d->f2_env, 0, 127);
    r->fold_type  = ul_ar_cfg[ti].fold_type;
    r->fold_amt   = ul_ar_cfg[ti].fold_amt;
    r->sub_lvl    = d->sub_lvl;
    r->sub_oct    = d->sub_oct & 3u;
    r->drift      = d->drift;
    r->du_eng     = du->eng;
    r->du_topo    = du->topo;
    r->du_mix     = du->mix;
    r->du_shape   = du->shape;
    r->du_xmod    = du->xmod;
    r->ins1[0]    = (uint8_t)clamp(t->p[P_ITYPE], 0, 127);
    r->ins1[1]    = (uint8_t)clamp(t->p[P_IA], 0, 127);
    r->ins1[2]    = (uint8_t)clamp(t->p[P_IB], 0, 127);
    r->ins1[3]    = (uint8_t)clamp(t->p[P_IC], 0, 127);
    r->ins1[4]    = (uint8_t)clamp(t->p[P_IMIX], 0, 127);
    r->ins2[0]    = ul_ext.ins2[ti].type;
    r->ins2[1]    = ul_ext.ins2[ti].a;
    r->ins2[2]    = ul_ext.ins2[ti].b;
    r->ins2[3]    = ul_ext.ins2[ti].c;
    r->ins2[4]    = ul_ext.ins2[ti].mix;
    r->ins3[0]    = ul_ins3[ti].type;
    r->ins3[1]    = ul_ins3[ti].a;
    r->ins3[2]    = ul_ins3[ti].b;
    r->ins3[3]    = ul_ins3[ti].c;
    r->ins3[4]    = ul_ins3[ti].mix;
    if (ul_arp_cfg[ti].pat_src || ul_arp_cfg[ti].entropy || ul_arp_cfg[ti].step_off || ul_arp_cfg[ti].seq_flags) {
        r->rsv[0] = (uint8_t)(0x80u | (ul_arp_cfg[ti].pat_src & 0x7Fu));
        r->rsv[1] = (uint8_t)(ul_arp_cfg[ti].root_mode % ARPR_N);
        r->rsv[2] = (uint8_t)ul_arp_cfg[ti].step_off;
        r->rsv[3] = ul_arp_cfg[ti].entropy;
        r->rsv[4] = ul_arp_cfg[ti].seq_flags;
    }
    if (name && name[0]) {
        for (i = 0; i < 12u && name[i]; i++)
            r->name[i] = name[i];
    }
    return sizeof *r;
}

static int ul_ulp2_apply(track_t *t, const uint8_t *buf, uint32_t bytes)
{
    ul_ulp2_hdr_t hdr;
    ul_ulp1_rec_t base;
    uint32_t min_sz = (uint32_t)(sizeof(ul_ulp2_hdr_t) + sizeof(ul_ulp1_rec_t));
    const uint8_t *payload;
    uint32_t trail_off;
    if (!t || !buf || bytes < min_sz || memcmp(buf, "ULP2", 4u) != 0)
        return 0;
    memcpy(&hdr, buf, sizeof hdr);
    memcpy(&base, buf + sizeof hdr, sizeof base);
    if (hdr.payload_sz > bytes - min_sz)
        return 0;
    if (memcmp(base.magic, "ULP1", 4u) != 0)
        memcpy(base.magic, "ULP1", 4u);
    if (base.engine >= NENGINES && hdr.engine < NENGINES)
        base.engine = hdr.engine;
    if (!ul_ulp1_apply(t, &base))
        return 0;
    if (hdr.flags & ULP2_FLG_MONO)
        t->p[P_VOICE] = V_MONO;
    payload = buf + min_sz;
    ul_ulp2_apply_payload(t, &hdr, payload, hdr.payload_sz);
    trail_off = min_sz + hdr.payload_sz;
    if (bytes >= trail_off + 68u && memcmp(buf + trail_off, "SGTX", 4u) == 0)
        ul_ulp2_apply_sgtx(trk_index(t) % NTRK, buf + trail_off + 4u, 64u);
    ul_preset_base_capture(t);
    return 1;
}

static uint32_t ul_ulp2_pack(const track_t *t, const char *name, const char *author,
                             const char *tags, uint8_t cat2, uint8_t *dst, uint32_t cap)
{
    ul_ulp2_hdr_t hdr;
    ul_ulp1_rec_t base;
    uint32_t ti, off, pos, i, n_smat = 0u;
    uint32_t min_sz = (uint32_t)(sizeof(ul_ulp2_hdr_t) + sizeof(ul_ulp1_rec_t));
    uint8_t c2;
    if (!t || !dst || cap < min_sz)
        return 0u;
    ti = trk_index(t) % NTRK;
    (void)ul_ulp1_pack(t, name, &base);
    c2 = cat2;
#ifdef FELUCCA_CATEGORY
    if (!c2)
        c2 = (uint8_t)cat2_from_legacy(track_cat(t));
    if (c2 >= CAT2_N)
        c2 = CAT2_OTHER;
#endif
    memset(&hdr, 0, sizeof hdr);
    memcpy(hdr.magic, "ULP2", 4u);
    hdr.version = ULP2_VERSION;
    hdr.engine  = base.engine;
    hdr.cat2    = c2;
    hdr.flags   = (uint16_t)(((t->p[P_VOICE] == V_MONO) ? ULP2_FLG_MONO : 0u) |
                             (((uint32_t)c2 & 0x1Fu) << ULP2_FLG_CAT2_SH));

    pos = min_sz;

    /* "META" TLV */
    if (pos + 8u + sizeof(ul_ulp2_meta_t) <= cap) {
        ul_ulp2_meta_t meta;
        uint32_t nl = 0u, al = 0u, tl = 0u;
        memset(&meta, 0, sizeof meta);
        if (name) {
            while (name[nl] && nl < sizeof meta.name) { meta.name[nl] = name[nl]; nl++; }
        }
        if (author) {
            while (author[al] && al < sizeof meta.author) { meta.author[al] = author[al]; al++; }
        }
        if (tags) {
            while (tags[tl] && tl < sizeof meta.tags) { meta.tags[tl] = tags[tl]; tl++; }
        }
        meta.name_len = (uint8_t)nl;
        meta.auth_len = (uint8_t)al;
        meta.tag_len  = (uint8_t)tl;
        for (i = 0u; i < 8u; i++)
            meta.macros[i] = (uint8_t)ul_mac_v[ti][i];
        memcpy(dst + pos, "META", 4u);
        ul_ulp2_wr32(dst + pos + 4u, (uint32_t)sizeof meta);
        memcpy(dst + pos + 8u, &meta, sizeof meta);
        pos += 8u + (uint32_t)sizeof meta;
    }

    /* "SMAT" TLV (up to 16 active routes) */
    for (i = 0u; i < UL_SMAT_SLOTS && n_smat < 16u; i++) {
        if (ul_smat[ti][i].src && ul_smat[ti][i].dst)
            n_smat++;
    }
    if (n_smat > 0u) {
        uint32_t clen = 1u + n_smat * (uint32_t)sizeof(ul_ulp2_smat_ent_t);
        if (pos + 8u + clen <= cap) {
            uint32_t w = 0u;
            memcpy(dst + pos, "SMAT", 4u);
            ul_ulp2_wr32(dst + pos + 4u, clen);
            dst[pos + 8u] = (uint8_t)n_smat;
            for (i = 0u; i < UL_SMAT_SLOTS && w < n_smat; i++) {
                if (ul_smat[ti][i].src && ul_smat[ti][i].dst) {
                    ul_ulp2_smat_ent_t ent;
                    ent.src   = ul_smat[ti][i].src;
                    ent.dst   = ul_smat[ti][i].dst;
                    ent.curve = ul_smat[ti][i].curve;
                    ent.pol   = ul_smat[ti][i].pol;
                    ent.amt   = ul_smat[ti][i].amt;
                    ent.flags = ul_smat[ti][i].flags;
                    memcpy(dst + pos + 9u + w * sizeof ent, &ent, sizeof ent);
                    w++;
                }
            }
            hdr.flags |= ULP2_FLG_HAS_SMAT;
            pos += 8u + clen;
        }
    }
    /* v5.28 "SMVA" TLV: per-slot VIA secondary depth modulator (1B count + N * 2B {slot, via_src}) */
    {
        uint32_t n_via = 0u;
        for (i = 0u; i < UL_SMAT_SLOTS; i++) {
            if (ul_smat_via[ti][i] != 0u)
                n_via++;
        }
        if (n_via > 0u) {
            uint32_t clen = 1u + n_via * 2u;
            if (pos + 8u + clen <= cap) {
                uint32_t w = 0u;
                memcpy(dst + pos, "SMVA", 4u);
                ul_ulp2_wr32(dst + pos + 4u, clen);
                dst[pos + 8u] = (uint8_t)n_via;
                for (i = 0u; i < UL_SMAT_SLOTS && w < n_via; i++) {
                    if (ul_smat_via[ti][i] != 0u) {
                        dst[pos + 9u + w * 2u] = (uint8_t)i;
                        dst[pos + 10u + w * 2u] = ul_smat_via[ti][i];
                        w++;
                    }
                }
                pos += 8u + clen;
            }
        }
    }

    /* "MODQ" TLV */
    {
        uint8_t mmask = 0u;
        for (i = 0u; i < 8u; i++) {
            if (ul_mac_v[ti][i] != 0)
                mmask |= (uint8_t)(1u << i);
        }
        lfo2_ensure_defaults();
        if ((lfo2_cfg[ti].p[L2_RATE] != 48u || lfo2_cfg[ti].p[L2_WAVE] != 0u || lfo2_cfg[ti].p[L2_FADE] != 0u ||
             ul_mseg_cfg[ti].mode != 0u || mmask != 0u) &&
            pos + 8u + sizeof(ul_ulp2_modq_t) <= cap) {
            ul_ulp2_modq_t mq;
            mq.lfo2_rate = lfo2_cfg[ti].p[L2_RATE];
            mq.lfo2_wave = lfo2_cfg[ti].p[L2_WAVE];
            mq.lfo2_fade = lfo2_cfg[ti].p[L2_FADE];
            mq.mseg_mode = ul_mseg_cfg[ti].mode;
            mq.mseg_rate = ul_mseg_cfg[ti].rate;
            mq.macros_valid_mask = mmask;
            for (i = 0u; i < 8u; i++)
                mq.macros[i] = (uint8_t)ul_mac_v[ti][i];
            memcpy(dst + pos, "MODQ", 4u);
            ul_ulp2_wr32(dst + pos + 4u, (uint32_t)sizeof mq);
            memcpy(dst + pos + 8u, &mq, sizeof mq);
            pos += 8u + (uint32_t)sizeof mq;
        }
    }

    /* "SGTX" TLV for VOX SING */
    if (t->eng_req % NENGINES == ENGI_VOXSING && pos + 8u + 64u <= cap) {
        uint32_t tlen = (uint32_t)str_len(ul_sing_cfg[ti].text);
        uint8_t *tx = dst + pos + 8u;
        if (tlen > UL_SING_TXT_MAX) tlen = UL_SING_TXT_MAX;
        memcpy(dst + pos, "SGTX", 4u);
        ul_ulp2_wr32(dst + pos + 4u, 64u);
        tx[0] = ul_sing_cfg[ti].lang;
        tx[1] = ul_sing_cfg[ti].adv_mode;
        tx[2] = ul_sing_cfg[ti].speed;
        tx[3] = (uint8_t)tlen;
        memset(tx + 4u, 0, UL_SING_TXT_MAX);
        memcpy(tx + 4u, ul_sing_cfg[ti].text, tlen);
        pos += 8u + 64u;
    }

#ifdef UNLEASHED_UL_SURGE2_STATE_H
    if (t->eng_req % NENGINES == ENGI_SURGE && ul_sx2_active[ti]) {
        uint32_t s, o, nw = 0u;
        for (s = 0u; s < 2u; s++) {
            for (o = 0u; o < 3u; o++) {
                if (ul_sx2_wt_bind[ti][s][o].wt_hash || ul_sx2_wt_bind[ti][s][o].wt_name[0])
                    nw++;
            }
        }
        if (nw > 0u) {
            uint32_t clen = 1u + nw * (uint32_t)sizeof(ul_ulp2_wtbl_ent_t);
            if (pos + 8u + clen <= cap) {
                uint32_t w = 0u;
                memcpy(dst + pos, "WTBL", 4u);
                ul_ulp2_wr32(dst + pos + 4u, clen);
                dst[pos + 8u] = (uint8_t)nw;
                for (s = 0u; s < 2u; s++) {
                    for (o = 0u; o < 3u; o++) {
                        if (ul_sx2_wt_bind[ti][s][o].wt_hash || ul_sx2_wt_bind[ti][s][o].wt_name[0]) {
                            ul_ulp2_wtbl_ent_t ent;
                            memset(&ent, 0, sizeof ent);
                            ent.scene   = (uint8_t)s;
                            ent.osc     = (uint8_t)o;
                            ent.wt_hash = ul_sx2_wt_bind[ti][s][o].wt_hash;
                            memcpy(ent.wt_name, ul_sx2_wt_bind[ti][s][o].wt_name, sizeof ent.wt_name);
                            memcpy(dst + pos + 9u + w * sizeof ent, &ent, sizeof ent);
                            w++;
                        }
                    }
                }
                hdr.flags |= ULP2_FLG_HAS_WT;
                pos += 8u + clen;
            }
        }
        if (pos + 8u + sizeof(ul_sx2_cfg_t) <= cap) {
            memcpy(dst + pos, "SX2P", 4u);
            ul_ulp2_wr32(dst + pos + 4u, (uint32_t)sizeof(ul_sx2_cfg_t));
            memcpy(dst + pos + 8u, &ul_sx2_cfg[ti], sizeof(ul_sx2_cfg_t));
            hdr.flags |= ULP2_FLG_HAS_SX2P;
            pos += 8u + (uint32_t)sizeof(ul_sx2_cfg_t);
        }
    }
#endif

    off = pos - min_sz;
    hdr.payload_sz = off;
    memcpy(dst, &hdr, sizeof hdr);
    memcpy(dst + sizeof hdr, &base, sizeof base);
    return pos;
}

static uint32_t fs1_lib_count(void)
{
    return fs1.lib_count;
}

static const ul_ulp1_rec_t *fs1_lib_rec(uint32_t idx)
{
    return idx < fs1.lib_count ? &fs1.lib_recs[idx] : 0;
}

static const ul_lib_meta_t *fs1_lib_meta(uint32_t idx)
{
    return idx < fs1.lib_count ? &fs1.lib_meta[idx] : 0;
}

static int fs1_lib_apply(track_t *t, uint32_t idx)
{
    uint32_t ti, off, len;
    if (!t || idx >= fs1.lib_count)
        return 0;
    if (!ul_ulp1_apply(t, &fs1.lib_recs[idx]))
        return 0;
    ti = trk_index(t) % NTRK;
    trk_init_flag[ti] = 0u;
    trk_ext_lib[ti] = (uint16_t)(idx + 1u);
    off = fs1.lib_blob_off[idx];
    len = fs1.lib_blob_len[idx];
    if (len > 0u && off <= FS1_LIB_BLOB_CAP && len <= FS1_LIB_BLOB_CAP - off) {
        const uint8_t *blob = lib_blob_pool + off;
        if (len >= sizeof(ul_ulp2_hdr_t) && memcmp(blob, "ULP2", 4u) == 0) {
            ul_ulp2_hdr_t hdr;
            memcpy(&hdr, blob, sizeof hdr);
            if (hdr.flags & ULP2_FLG_MONO)
                t->p[P_VOICE] = V_MONO;
            if (hdr.payload_sz <= len - sizeof hdr) {
                ul_ulp2_apply_payload(t, &hdr, blob + sizeof hdr, hdr.payload_sz);
                if (len >= sizeof hdr + hdr.payload_sz + 68u &&
                    memcmp(blob + sizeof hdr + hdr.payload_sz, "SGTX", 4u) == 0) {
                    ul_ulp2_apply_sgtx(ti, blob + sizeof hdr + hdr.payload_sz + 4u, 64u);
                }
            }
            ul_preset_base_capture(t);
            return 1;
        }
        memset(ul_smat[ti], 0, sizeof ul_smat[ti]);
        memset(ul_smat_via[ti], 0, sizeof ul_smat_via[ti]);
        ul_smat_refresh_flags(ti);
        ul_duell_reset_macros(ti);
#ifdef UNLEASHED_UL_SURGE2_STATE_H
        ul_sx2_reset(ti);
#endif
        if (len >= 68u && memcmp(blob, "SGTX", 4u) == 0)
            ul_ulp2_apply_sgtx(ti, blob + 4u, 64u);
    } else {
        memset(ul_smat[ti], 0, sizeof ul_smat[ti]);
        memset(ul_smat_via[ti], 0, sizeof ul_smat_via[ti]);
        ul_smat_refresh_flags(ti);
        ul_duell_reset_macros(ti);
#ifdef UNLEASHED_UL_SURGE2_STATE_H
        ul_sx2_reset(ti);
#endif
    }
    ul_preset_base_capture(t);
    return 1;
}

static void fs1_bank_close(void)
{
    fs1.bank_open = 0;
    fs1.bank_count = 0;
    fs1.bank_cur = 0;
    fs1.bank_file[0] = 0;
    fs1.ui_ver++;
    ui.force = 1;
}

static int fs1_bank_load_idx(uint32_t idx)
{
    char msg[40] = "SX: ";
    const ul_ulp1_rec_t *rec;
    const char *nm;
    uint32_t i;
    if (!fs1.bank_open || idx >= fs1.bank_count)
        return 0;
    if (fs1.bank_open == 2u) {
        if (!fs1_lib_apply(TSEL, idx))
            return 0;
        rec = &fs1.lib_recs[idx];
        nm = fs1.lib_meta[idx].full_name[0] ? fs1.lib_meta[idx].full_name : rec->name;
    } else {
        rec = &fs1.bank_recs[idx];
        if (fs1.bank_lib_idx[idx] >= 0 && (uint32_t)fs1.bank_lib_idx[idx] < fs1.lib_count) {
            if (!fs1_lib_apply(TSEL, (uint32_t)fs1.bank_lib_idx[idx]))
                return 0;
            nm = fs1.lib_meta[fs1.bank_lib_idx[idx]].full_name[0]
               ? fs1.lib_meta[fs1.bank_lib_idx[idx]].full_name : rec->name;
        } else {
            if (!ul_ulp1_apply(TSEL, rec))
                return 0;
            nm = rec->name;
        }
    }
    fs1.bank_cur = (uint16_t)(idx + 1u);
    fs1.ui_ver++;
    for (i = 0; i < 28u && nm[i]; i++)
        msg[4u + i] = nm[i];
    msg[4u + i] = 0;
    ui_message(msg);
    return 1;
}

static void fs1_ulp1_norm10(char *out, const char *s)
{
    uint32_t n = 0, i;
    for (i = 0; i < 12u && s[i] && n < 10u; i++) {
        char c = s[i];
        if (c >= 'a' && c <= 'z') c = (char)(c - 'a' + 'A');
        if ((c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9'))
            out[n++] = c;
    }
    out[n] = 0;
}

static uint32_t fs1_ulp1_sig(const ul_ulp1_rec_t *r)
{
    char nm[12];
    uint32_t h = 2166136261u, i;
    fs1_ulp1_norm10(nm, r->name);
    h = (h ^ r->engine) * 16777619u;
    for (i = 0; nm[i]; i++)
        h = (h ^ (uint8_t)nm[i]) * 16777619u;
    for (i = 0; i < 8u; i++)
        h = (h ^ (uint8_t)r->e[i] ^ (uint8_t)((uint16_t)r->e[i] >> 8)) * 16777619u;
    h = (h ^ r->f2_type ^ r->fold_type ^ r->du_eng) * 16777619u;
    return h ? h : 1u;
}

static int fs1_is_builtin_surge_dup(const ul_ulp1_rec_t *r)
{
    char na[12], nb[12];
    uint32_t i;
    const engine_t *en = ENGINES[ENGI_SURGE];
    if (r->engine != ENGI_SURGE || !en || !en->presets)
        return 0;
    fs1_ulp1_norm10(na, r->name);
    if (!na[0]) return 0;
    for (i = 0; i < en->npresets; i++) {
        fs1_ulp1_norm10(nb, en->presets[i].name);
        if (strcmp(na, nb) == 0 && r->e[0] == en->presets[i].e[0])
            return 1;
    }
    return 0;
}

static uint32_t fs1_ulp2_sig(const ul_ulp1_rec_t *r, const ul_ulp2_hdr_t *hdr,
                             const ul_lib_meta_t *meta, const uint8_t *payload, uint32_t payload_sz)
{
    uint32_t h = fs1_ulp1_sig(r), i;
    if (meta && meta->full_name[0]) {
        for (i = 0u; meta->full_name[i]; i++) {
            char c = meta->full_name[i];
            if (c >= 'a' && c <= 'z') c = (char)(c - 'a' + 'A');
            if ((c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9'))
                h = (h ^ (uint8_t)c) * 16777619u;
        }
    }
    if (hdr)
        h = (h ^ hdr->cat2 ^ (uint8_t)hdr->flags ^ (uint8_t)(hdr->flags >> 8)) * 16777619u;
    if (meta && meta->wt_hash)
        h = (h ^ meta->wt_hash) * 16777619u;
    if (payload && payload_sz) {
        h = (h ^ payload_sz) * 16777619u;
        for (i = 0u; i < payload_sz; i++)
            h = (h ^ payload[i]) * 16777619u;
    }
    return h ? h : 1u;
}

static int fs1_lib_add_ulp1_ex(const ul_ulp1_rec_t *r, const uint8_t *sgtx_68, uint32_t *out_idx)
{
    ul_ulp1_rec_t rec;
    uint32_t sig, i, idx;
    if (out_idx) *out_idx = 0xFFFFFFFFu;
    if (!r || memcmp(r->magic, "ULP1", 4u) != 0 || r->engine >= NENGINES)
        return -1;
    rec = *r;
    rec.engine = ul_engine_resolve_alias(rec.engine);
    if (fs1_is_builtin_surge_dup(&rec)) {
        fs1.lib_dedup_skip++;
        return 0;
    }
    sig = fs1_ulp1_sig(&rec);
    if (sgtx_68) {
        for (i = 0u; i < 68u; i++)
            sig = (sig ^ sgtx_68[i]) * 16777619u;
        if (!sig) sig = 1u;
    }
    for (i = 0; i < fs1.lib_count; i++) {
        if (fs1.lib_hashes[i] == sig) {
            fs1.lib_dedup_skip++;
            if (out_idx) *out_idx = i;
            return 0;
        }
    }
    if (fs1.lib_count >= FS1_MAX_LIB)
        return -1;
    idx = fs1.lib_count;
    fs1.lib_hashes[idx] = sig;
    fs1.lib_recs[idx] = rec;
    ul_ulp2_extract_meta(&rec, 0, 0, 0, &fs1.lib_meta[idx]);
    fs1.lib_blob_off[idx] = 0u;
    fs1.lib_blob_len[idx] = 0u;
    if (sgtx_68 && memcmp(sgtx_68, "SGTX", 4u) == 0 && fs1.lib_blob_used + 68u <= FS1_LIB_BLOB_CAP) {
        fs1.lib_blob_off[idx] = fs1.lib_blob_used;
        fs1.lib_blob_len[idx] = 68u;
        memcpy(lib_blob_pool + fs1.lib_blob_used, sgtx_68, 68u);
        fs1.lib_blob_used += 68u;
    }
    fs1.lib_count++;
    if (out_idx) *out_idx = idx;
    return 1;
}

/* Add one ULP1 preset into the unified RAM library with strict dedup (1=added, 0=dup, -1=full/bad). */
static int fs1_lib_add_dedup(const ul_ulp1_rec_t *r)
{
    return fs1_lib_add_ulp1_ex(r, 0, 0);
}

static int fs1_lib_add_ulp2_ex(const uint8_t *buf, uint32_t bytes, const char *fallback_label,
                               uint32_t *out_idx, uint32_t *consumed_out)
{
    ul_ulp2_hdr_t hdr;
    ul_ulp1_rec_t base;
    ul_lib_meta_t meta;
    uint32_t min_sz = (uint32_t)(sizeof(ul_ulp2_hdr_t) + sizeof(ul_ulp1_rec_t));
    const uint8_t *payload;
    const uint8_t *sgtx_68 = 0;
    uint32_t trail_off, sig, i, idx, ext_sz;

    if (out_idx) *out_idx = 0xFFFFFFFFu;
    if (consumed_out) *consumed_out = 0u;
    if (!buf || bytes < min_sz || memcmp(buf, "ULP2", 4u) != 0)
        return -1;
    memcpy(&hdr, buf, sizeof hdr);
    memcpy(&base, buf + sizeof hdr, sizeof base);
    if (hdr.payload_sz > bytes - min_sz)
        return -1;

    trail_off = min_sz + hdr.payload_sz;
    if (bytes >= trail_off + 68u && memcmp(buf + trail_off, "SGTX", 4u) == 0) {
        sgtx_68 = buf + trail_off;
        if (consumed_out) *consumed_out = trail_off + 68u;
    } else {
        if (consumed_out) *consumed_out = trail_off;
    }

    if (memcmp(base.magic, "ULP1", 4u) != 0)
        memcpy(base.magic, "ULP1", 4u);
    if (base.engine >= NENGINES && hdr.engine < NENGINES)
        base.engine = hdr.engine;
    if (base.engine >= NENGINES)
        return -1;
    base.engine = ul_engine_resolve_alias(base.engine);
    if (hdr.flags & ULP2_FLG_MONO)
        base.flags |= 1u;

    payload = buf + min_sz;
    ul_ulp2_extract_meta(&base, &hdr, payload, hdr.payload_sz, &meta);
    if (!base.name[0] && meta.full_name[0]) {
        for (i = 0u; i < 12u && meta.full_name[i]; i++)
            base.name[i] = meta.full_name[i];
    }
    if (!base.name[0] && fallback_label && fallback_label[0]) {
        for (i = 0u; i < 12u && fallback_label[i] && fallback_label[i] != '.'; i++)
            base.name[i] = fallback_label[i];
        if (!meta.full_name[0])
            ul_ulp2_copy_zstr(meta.full_name, sizeof meta.full_name, fallback_label, 32u);
    }

    if (!(hdr.flags & (ULP2_FLG_HAS_SMAT | ULP2_FLG_HAS_WT | ULP2_FLG_HAS_SX2P)) &&
        !meta.has_smat && !meta.has_sx2p && !meta.wt_hash &&
        fs1_is_builtin_surge_dup(&base)) {
        fs1.lib_dedup_skip++;
        return 0;
    }

    sig = fs1_ulp2_sig(&base, &hdr, &meta, payload, hdr.payload_sz);
    if (sgtx_68) {
        for (i = 0u; i < 68u; i++)
            sig = (sig ^ sgtx_68[i]) * 16777619u;
        if (!sig) sig = 1u;
    }
    for (i = 0u; i < fs1.lib_count; i++) {
        if (fs1.lib_hashes[i] == sig) {
            fs1.lib_dedup_skip++;
            if (out_idx) *out_idx = i;
            return 0;
        }
    }
    if (fs1.lib_count >= FS1_MAX_LIB)
        return -1;

    idx = fs1.lib_count;
    fs1.lib_hashes[idx] = sig;
    fs1.lib_recs[idx] = base;
    fs1.lib_meta[idx] = meta;
    fs1.lib_blob_off[idx] = 0u;
    fs1.lib_blob_len[idx] = 0u;

    ext_sz = (uint32_t)sizeof(ul_ulp2_hdr_t) + hdr.payload_sz + (sgtx_68 ? 68u : 0u);
    if (fs1.lib_blob_used + ext_sz <= FS1_LIB_BLOB_CAP) {
        uint8_t *dst = lib_blob_pool + fs1.lib_blob_used;
        memcpy(dst, &hdr, sizeof hdr);
        if (hdr.payload_sz)
            memcpy(dst + sizeof hdr, payload, hdr.payload_sz);
        if (sgtx_68)
            memcpy(dst + sizeof hdr + hdr.payload_sz, sgtx_68, 68u);
        fs1.lib_blob_off[idx] = fs1.lib_blob_used;
        fs1.lib_blob_len[idx] = ext_sz;
        fs1.lib_blob_used += ext_sz;
    }

    fs1.lib_count++;
    if (out_idx) *out_idx = idx;
    return 1;
}

static int fs1_prst_file_done(const char *fn)
{
    uint32_t fh = dwv_name_hash(fn), i;
    if (!fh) return 1;
    for (i = 0; i < fs1.prst_files_n; i++)
        if (fs1.prst_files_hash[i] == fh)
            return 1;
    return 0;
}

static void fs1_mark_prst_file_done(const char *fn)
{
    uint32_t fh = dwv_name_hash(fn);
    if (fh && !fs1_prst_file_done(fn) && fs1.prst_files_n < FS1_MAX_FILES)
        fs1.prst_files_hash[fs1.prst_files_n++] = fh;
}

static int fs1_lib_import_mem(const uint8_t *buf, uint32_t bytes, const char *label, uint32_t *out_idx)
{
    int added = 0, any_ok = 0;
    if (out_idx) *out_idx = 0xFFFFFFFFu;
    if (!buf || bytes < 8u)
        return -1;
    if (bytes >= sizeof(ul_ulp1_rec_t) && memcmp(buf, "ULP1", 4u) == 0) {
        ul_ulp1_rec_t rec;
        const uint8_t *sgtx = 0;
        uint32_t idx = 0xFFFFFFFFu, i;
        int rv;
        memcpy(&rec, buf, sizeof rec);
        if (!rec.name[0] && label && label[0]) {
            for (i = 0u; i < 12u && label[i] && label[i] != '.'; i++)
                rec.name[i] = label[i];
        }
        if (bytes >= sizeof(ul_ulp1_rec_t) + 68u && memcmp(buf + sizeof(ul_ulp1_rec_t), "SGTX", 4u) == 0)
            sgtx = buf + sizeof(ul_ulp1_rec_t);
        rv = fs1_lib_add_ulp1_ex(&rec, sgtx, &idx);
        if (rv < 0) return -1;
        if (out_idx) *out_idx = idx;
        fs1.ui_ver++;
        return rv;
    } else if (bytes >= sizeof(ul_ulp2_hdr_t) + sizeof(ul_ulp1_rec_t) && memcmp(buf, "ULP2", 4u) == 0) {
        uint32_t idx = 0xFFFFFFFFu, consumed = 0u;
        int rv = fs1_lib_add_ulp2_ex(buf, bytes, label, &idx, &consumed);
        if (rv < 0) return -1;
        if (out_idx) *out_idx = idx;
        fs1.ui_ver++;
        return rv;
    } else if (memcmp(buf, "ULB1", 4u) == 0) {
        uint32_t cnt = fs1_rd16(buf + 4), rsz = fs1_rd16(buf + 6), i;
        if (rsz != sizeof(ul_ulp1_rec_t) || cnt == 0u)
            return -1;
        for (i = 0; i < cnt && 8u + (i + 1u) * rsz <= bytes; i++) {
            ul_ulp1_rec_t rec;
            uint32_t idx = 0xFFFFFFFFu;
            int rv;
            memcpy(&rec, buf + 8u + i * rsz, sizeof rec);
            rv = fs1_lib_add_ulp1_ex(&rec, 0, &idx);
            if (rv >= 0) {
                any_ok = 1;
                if (out_idx && *out_idx == 0xFFFFFFFFu)
                    *out_idx = idx;
            }
            if (rv > 0) added++;
        }
        if (!any_ok) return -1;
        fs1.ui_ver++;
        return added;
    } else if (memcmp(buf, "ULB2", 4u) == 0) {
        uint32_t cnt = fs1_rd16(buf + 4), ver = fs1_rd16(buf + 6), i, pos = 8u;
        if ((ver != 0u && ver != 1u) || cnt == 0u)
            return -1;
        for (i = 0; i < cnt && pos + sizeof(ul_ulp2_hdr_t) + sizeof(ul_ulp1_rec_t) <= bytes; i++) {
            uint32_t idx = 0xFFFFFFFFu, consumed = 0u;
            int rv = fs1_lib_add_ulp2_ex(buf + pos, bytes - pos, label, &idx, &consumed);
            if (consumed == 0u)
                break;
            if (rv >= 0) {
                any_ok = 1;
                if (out_idx && *out_idx == 0xFFFFFFFFu)
                    *out_idx = idx;
            }
            if (rv > 0) added++;
            pos += consumed;
        }
        if (!any_ok) return -1;
        fs1.ui_ver++;
        return added;
    }
    return -1;
}

static int fs1_import_prst_blob_dedup(const uint8_t *buf, uint32_t bytes, const char *fn)
{
    int added = fs1_lib_import_mem(buf, bytes, fn, 0);
    if (fn) fs1_mark_prst_file_done(fn);
    return added > 0 ? added : 0;
}

static void fs1_on_sync_wt_done(int rc, uint32_t bytes)
{
    if (rc == FS1_OK && bytes > 0u) {
        const char *base = fs1.job_path, *q = fs1.job_path;
        while (*q) { if (*q == '/') base = q + 1; q++; }
        int rv = dwv_ext_import_dedup(fs1.buf, bytes, base);
        if (rv > 0) fs1.sync_added_wt++;
        else if (rv == 0) fs1.wt_dedup_skip++;
    }
    fs1.ui_ver++;
    ui.force = 1;
}

static void fs1_on_sync_prst_done(int rc, uint32_t bytes)
{
    if (rc == FS1_OK && bytes > 0u) {
        const char *base = fs1.job_path, *q = fs1.job_path;
        while (*q) { if (*q == '/') base = q + 1; q++; }
        fs1.sync_added_prst += (uint16_t)fs1_import_prst_blob_dedup(fs1.buf, bytes, base);
    }
    fs1.ui_ver++;
    ui.force = 1;
}

static void fs1_on_sync_tun_done(int rc, uint32_t bytes)
{
    if (rc == FS1_OK && bytes > 0u) {
        const char *base = fs1.job_path, *q = fs1.job_path;
        while (*q) { if (*q == '/') base = q + 1; q++; }
        fs1_mark_prst_file_done(base);
        if (fs1_is_ext_ci(base, ".kbm")) {
            if (ul_kbm_import_dedup(fs1.buf, bytes, base, 0) > 0)
                fs1.sync_added_tun++;
        } else {
            if (ul_scala_import_dedup(fs1.buf, bytes, base, 0) > 0)
                fs1.sync_added_tun++;
        }
    }
    fs1.ui_ver++;
    ui.force = 1;
}

static void ul_usr_phr_cache_blob(const char *base_name, const uint8_t *buf, uint32_t bytes);
static void ul_usr_phr_sync_clear(void);

static void fs1_on_sync_phr_done(int rc, uint32_t bytes)
{
    if (rc == FS1_OK && bytes > 0u) {
        const char *base = fs1.job_path, *q = fs1.job_path;
        while (*q) { if (*q == '/') base = q + 1; q++; }
        ul_usr_phr_cache_blob(base, fs1.buf, bytes);
    }
    fs1.ui_ver++;
    ui.force = 1;
}

static void fs1_sync_start(int manual)
{
    if (!fs1.available) return;
    if (manual) {
        fs1_invalidate_all();
        fs1.prst_files_n = 0;
        fs1.sync_manual = 1u;
    } else if (fs1.sync_active) {
        return;
    }
    fs1.sync_active = 1u;
    fs1.sync_phase = 1u;
    fs1.sync_idx = 0u;
    fs1.sync_added_prst = 0u;
    fs1.sync_added_wt = 0u;
    fs1.sync_added_tun = 0u;
}

static void fs1_sync_tick(void)
{
    if (!fs1.sync_active || !fs1.available || fs1_busy())
        return;
    if (fs1.sync_phase == 1u) {
        fs1.sync_phase = 2u;
        fs1.sync_idx = 0u;
        if (!fs1.scanned[FS1_KIND_WTAB]) {
            if (fs1_start_list(FS1_KIND_WTAB) > 0)
                return;
        }
    }
    if (fs1.sync_phase == 2u) {
        while (fs1.sync_idx < fs1.count[FS1_KIND_WTAB] && dwv_xcount < DWV_NX) {
            const char *fn = fs1.names[FS1_KIND_WTAB][fs1.sync_idx++];
            if (!dwv_ext_has_file(fn)) {
                if (fs1_start_read(FS1_KIND_WTAB, fn, fs1_on_sync_wt_done) > 0)
                    return;
            } else {
                fs1.wt_dedup_skip++;
            }
        }
        fs1.sync_phase = 3u;
        fs1.sync_idx = 0u;
    }
    if (fs1.sync_phase == 3u) {
        fs1.sync_phase = 4u;
        fs1.sync_idx = 0u;
        if (!fs1.scanned[FS1_KIND_PRST]) {
            if (fs1_start_list(FS1_KIND_PRST) > 0)
                return;
        }
    }
    if (fs1.sync_phase == 4u) {
        while (fs1.sync_idx < fs1.count[FS1_KIND_PRST] && fs1.lib_count < FS1_MAX_LIB) {
            const char *fn = fs1.names[FS1_KIND_PRST][fs1.sync_idx++];
            if (!fs1_prst_file_done(fn)) {
                if (fs1_start_read(FS1_KIND_PRST, fn, fs1_on_sync_prst_done) > 0)
                    return;
            }
        }
        fs1.sync_phase = 5u;
        fs1.sync_idx = 0u;
    }
    if (fs1.sync_phase == 5u) {
        fs1.sync_phase = 6u;
        fs1.sync_idx = 0u;
        if (!fs1.scanned[FS1_KIND_TUN]) {
            if (fs1_start_list(FS1_KIND_TUN) > 0)
                return;
        }
    }
    if (fs1.sync_phase == 6u) {
        while (fs1.sync_idx < fs1.count[FS1_KIND_TUN] &&
               (ul_scala_count() < UL_SCALA_SLOTS || ul_kbm_count() < UL_KBM_SLOTS)) {
            const char *fn = fs1.names[FS1_KIND_TUN][fs1.sync_idx++];
            if (!fs1_prst_file_done(fn)) {
                if (fs1_start_read(FS1_KIND_TUN, fn, fs1_on_sync_tun_done) > 0)
                    return;
            }
        }
        fs1.sync_phase = 7u;
        fs1.sync_idx = 0u;
    }
    if (fs1.sync_phase == 7u) {
        if (!fs1.scanned[FS1_KIND_MIDI]) {
            if (fs1_start_list(FS1_KIND_MIDI) > 0)
                return;
        }
        ul_mlib_sync_from_fs1();
        fs1.sync_phase = 8u;
        fs1.sync_idx = 0u;
    }
    if (fs1.sync_phase == 8u) {
        if (!fs1.scanned[FS1_KIND_PHR]) {
            if (fs1_start_list(FS1_KIND_PHR) > 0)
                return;
        }
        if (fs1.scanned[FS1_KIND_PHR])
            ul_usr_phr_sync_clear();
        fs1.sync_phase = 9u;
        fs1.sync_idx = 0u;
    }
    if (fs1.sync_phase == 9u) {
        while (fs1.sync_idx < fs1.count[FS1_KIND_PHR] && fs1.sync_idx < 64u) {
            const char *fn = fs1.names[FS1_KIND_PHR][fs1.sync_idx++];
            if (fs1_start_read(FS1_KIND_PHR, fn, fs1_on_sync_phr_done) > 0)
                return;
        }
        fs1.sync_active = 0u;
        fs1.sync_phase = 0u;
        fs1.ui_ver++;
        if (fs1.sync_manual) {
            char msg[28];
            fs1.sync_manual = 0u;
            if (!fs1.sync_added_prst && !fs1.sync_added_wt && !fs1.sync_added_tun) {
                ui_message("ALREADY SYNCED");
            } else {
                snprintf(msg, sizeof msg, "SYNC+%uP +%uW +%uT", fs1.sync_added_prst, fs1.sync_added_wt, fs1.sync_added_tun);
                ui_message(msg);
            }
        }
        ui.force = 1;
    }
}

static void fs1_on_read_done(int rc, uint32_t bytes)
{
    int ok = 0;
    if (rc == FS1_OK && bytes > 0u) {
        if (fs1.job_kind == FS1_KIND_PROJ) {
            if (bytes >= F12_HDR_SZ && memcmp(fs1.buf, F12_MAGIC_STR, 4u) == 0) {
                if (proj_load_f12(fs1.buf, bytes)) {
                    ok = 1;
                    ui_message("PROJECT LOADED");
                }
            } else if (proj_import(&proj_scratch, fs1.buf, (int)bytes) && !project_restore_runtime(&proj_scratch)) {
                ok = 1;
                proj_kept_now();
                ui_message("PROJECT LOADED");
            }
        } else if (fs1.job_kind == FS1_KIND_PAT) {
            if (fs1_unpack_pattern(fs1.buf, bytes, TSEL)) {
                ok = 1;
                ui_message("PATTERN LOADED");
            }
        } else if (fs1.job_kind == FS1_KIND_SONG) {
            if (fs1_unpack_song(fs1.buf, bytes)) {
                ok = 1;
                ui_message("SONG LOADED");
            }
        } else if (fs1.job_kind == FS1_KIND_P600 && fs1_p600_load_fn) {
            if (fs1_p600_load_fn(fs1.buf, bytes)) {
                ok = 1;
                ui_message("P600 SYX LOADED");
            }
        } else if (fs1.job_kind == FS1_KIND_WTAB) {
            uint32_t slot = (TSEL->eng_req % NENGINES == ENGI_DWAVE && (uint32_t)TSEL->p[P_E0] >= DWV_NTF)
                          ? ((uint32_t)TSEL->p[P_E0] - DWV_NTF) % DWV_NU : 0u;
            const char *base = fs1.job_path, *q = fs1.job_path;
            while (*q) { if (*q == '/') base = q + 1; q++; }
            if (dwv_import_surge_wt(slot, fs1.buf, bytes, base) || dwv_set_user_wt(slot, fs1.buf, bytes) || dwv_import_wav(slot, fs1.buf, bytes, base)) {
                if (TSEL->eng_req % NENGINES != ENGI_DWAVE)
                    set_engine(ENGI_DWAVE);
                TSEL->p[P_E0] = (int16_t)(DWV_NTF + slot);
                ok = 1;
                ui_message("WAVETABLE LOADED");
            }
        } else if (fs1.job_kind == FS1_KIND_SMP) {
            const char *base = fs1.job_path, *q = fs1.job_path;
            while (*q) { if (*q == '/') base = q + 1; q++; }
#ifdef UNLEASHED_UL_MULTISAMPLE_H
            if (fs1_is_ext_ci(base, ".sf2")) {
                uint32_t npres = 0u, j;
                if (ul_sf2_load_from_memory(fs1.buf, bytes, -1, &npres) > 0) {
                    ul_sfz_bank.manual_load = 1u;
                    for (j = 0u; j + 1u < UL_SFZ_PATH_LEN && base[j]; j++)
                        ul_sfz_bank.source_file[j] = base[j];
                    ul_sfz_bank.source_file[j] = 0;
                    fs1_sfz_pump_active = 0u;
                    if (TSEL->eng_req % NENGINES == ENGI_GRNSM) {
                        TSEL->p[P_E1] = 12; /* SFZ1 */
                    } else {
                        if (TSEL->eng_req % NENGINES != ENGI_SAMPLE)
                            set_engine(ENGI_SAMPLE);
                        TSEL->p[P_E0] = SMP_NALL; /* SF2/Z slot */
                    }
                    ok = 1;
                    ui_message("SF2 LOADED");
                }
            } else if (fs1_is_ext_ci(base, ".sfz")) {
                if (ul_sfz_load_from_memory((const char *)fs1.buf, bytes, 0, 0) > 0) {
                    uint32_t j;
                    ul_sfz_bank.manual_load = 1u;
                    for (j = 0u; j + 1u < UL_SFZ_PATH_LEN && base[j]; j++)
                        ul_sfz_bank.source_file[j] = base[j];
                    ul_sfz_bank.source_file[j] = 0;
                    fs1_sfz_pump_idx = 0u;
                    fs1_sfz_pump_active = 1u;
                    if (TSEL->eng_req % NENGINES == ENGI_SAMPLE) {
                        TSEL->p[P_E0] = SMP_NALL; /* SF2/Z slot */
                    } else {
                        if (TSEL->eng_req % NENGINES != ENGI_GRNSM) {
                            set_engine(ENGI_GRNSM);
                            TSEL->p[P_E0] = 0; /* SAMPLE mode */
                        }
                        TSEL->p[P_E1] = 12; /* SFZ1 */
                    }
                    ok = 1;
                    ui_message("SFZ LOADED");
                }
            } else
#endif
            {
                uint32_t nl = fs1_str_len(base);
                if (fs1_is_ext_ci(base, ".mp3") || fs1_is_ext_ci(base, ".ogg") ||
                    (nl >= 5u && base[nl - 5u] == '.' && fs1_is_ext_ci(base, "flac"))) {
                    if (ul_voc_load_audio_mem(fs1.buf, bytes, base) > 0) {
                        uint32_t ti = song.sel % NTRK;
                        ul_voc_cfg[ti].src = VOC_FILE;
                        if (ul_voc_cfg[ti].mix == 0u)
                            ul_voc_cfg[ti].mix = 100u;
                        ok = 1;
                        ui_message("VOC FILE LOADED");
                    }
                } else {
                    uint32_t slot = (TSEL->eng_req % NENGINES == ENGI_GRNSM &&
                                     TSEL->p[P_E1] >= 8 && TSEL->p[P_E1] < 8 + (int32_t)UL_USR_SMP_SLOTS)
                                  ? ((uint32_t)TSEL->p[P_E1] - 8u) % UL_USR_SMP_SLOTS : 0u;
                    if (ul_usr_import_wav(slot, fs1.buf, bytes, base)) {
                        if (TSEL->eng_req % NENGINES != ENGI_GRNSM) {
                            set_engine(ENGI_GRNSM);
                            TSEL->p[P_E0] = 0; /* SAMPLE mode */
                        }
                        TSEL->p[P_E1] = (int16_t)(8u + slot);
                        ok = 1;
                        ui_message("SAMPLE LOADED");
                    }
                }
            }
        } else if (fs1.job_kind == FS1_KIND_TXT) {
            uint32_t ti = trk_index(TSEL) % NTRK;
            uint32_t cp = bytes > 120u ? 120u : bytes;
            char raw[124];
            memcpy(raw, fs1.buf, cp);
            raw[cp] = 0;
            ul_sing_set_text(ti, raw, -1);
            if (TSEL->eng_req % NENGINES != ENGI_VOXSING)
                set_engine(ENGI_VOXSING);
            ok = 1;
            ui_message("SING TEXT LOADED");
        } else if (fs1.job_kind == FS1_KIND_TUN) {
            const char *base = fs1.job_path, *q = fs1.job_path;
            uint8_t slot = 0u;
            while (*q) { if (*q == '/') base = q + 1; q++; }
            if (fs1_is_ext_ci(base, ".kbm")) {
                if (ul_kbm_import_dedup(fs1.buf, bytes, base, &slot) >= 0) {
                    uint32_t ti = trk_index(TSEL) % NTRK;
                    ul_kbm_sel[ti] = (uint8_t)(slot + 1u);
                    ok = 1;
                    ui_message("KBM MAP LOADED");
                }
            } else if (ul_scala_import_dedup(fs1.buf, bytes, base, &slot) >= 0) {
                uint32_t ti = trk_index(TSEL) % NTRK;
                ts_cfg.trk[ti].micro_scl = (uint8_t)(TS_MICRO_COUNT + 2u + slot);
                ok = 1;
                ui_message("TUNING LOADED");
            }
        } else if (fs1.job_kind == FS1_KIND_PRST) {
            if (bytes >= sizeof(ul_ulp1_rec_t) && memcmp(fs1.buf, "ULP1", 4u) == 0) {
                ul_ulp1_rec_t rec;
                memcpy(&rec, fs1.buf, sizeof rec);
                if (ul_ulp1_apply(TSEL, &rec)) {
                    if (bytes >= sizeof(ul_ulp1_rec_t) + 68u && memcmp(fs1.buf + sizeof(ul_ulp1_rec_t), "SGTX", 4u) == 0) {
                        ul_ulp2_apply_sgtx(trk_index(TSEL) % NTRK, fs1.buf + sizeof(ul_ulp1_rec_t) + 4u, 64u);
                    }
                    fs1.bank_open = 0;
                    ok = 1;
                    ui_message("PRESET LOADED");
                }
            } else if (bytes >= sizeof(ul_ulp2_hdr_t) + sizeof(ul_ulp1_rec_t) && memcmp(fs1.buf, "ULP2", 4u) == 0) {
                if (ul_ulp2_apply(TSEL, fs1.buf, bytes)) {
                    fs1.bank_open = 0;
                    ok = 1;
                    ui_message("PRESET LOADED");
                }
            } else if (bytes >= ULP3_HDR_SZ && memcmp(fs1.buf, ULP3_MAGIC_STR, 4u) == 0) {
                if (ulp3_apply(fs1.buf, bytes)) {
                    fs1.bank_open = 0;
                    ok = 1;
                    ui_message("META PRESET LOADED");
                }
            } else if (bytes >= 8u && memcmp(fs1.buf, "ULB1", 4u) == 0) {
                uint32_t cnt = fs1_rd16(fs1.buf + 4);
                uint32_t rsz = fs1_rd16(fs1.buf + 6);
                if (rsz == sizeof(ul_ulp1_rec_t) && cnt > 0u) {
                    if (cnt > FS1_MAX_BANK) cnt = FS1_MAX_BANK;
                    if (8u + cnt * rsz <= bytes) {
                        const char *base = fs1.job_path, *q = fs1.job_path;
                        char msg[24];
                        uint32_t i;
                        while (*q) { if (*q == '/') base = q + 1; q++; }
                        memcpy(fs1.bank_recs, fs1.buf + 8u, cnt * rsz);
                        for (i = 0u; i < cnt; i++)
                            fs1.bank_lib_idx[i] = -1;
                        fs1.bank_count = (uint16_t)cnt;
                        fs1.bank_open = 1;
                        fs1.bank_cur = 1;
                        str_cpy(fs1.bank_file, base, sizeof fs1.bank_file);
                        (void)fs1_bank_load_idx(0u);
                        ok = 1;
                        str_cpy(msg, "BANK: ", sizeof msg);
                        str_cpy(msg + 6u, base, sizeof msg - 6u);
                        ui_message(msg);
                    }
                }
            } else if (bytes >= 8u && memcmp(fs1.buf, "ULB2", 4u) == 0) {
                uint32_t cnt = fs1_rd16(fs1.buf + 4);
                uint32_t ver = fs1_rd16(fs1.buf + 6);
                if ((ver == 0u || ver == 1u) && cnt > 0u) {
                    const char *base = fs1.job_path, *q = fs1.job_path;
                    char msg[24];
                    uint32_t pos = 8u, parsed = 0u;
                    while (*q) { if (*q == '/') base = q + 1; q++; }
                    if (cnt > FS1_MAX_BANK) cnt = FS1_MAX_BANK;
                    while (parsed < cnt && pos + sizeof(ul_ulp2_hdr_t) + sizeof(ul_ulp1_rec_t) <= bytes) {
                        ul_ulp2_hdr_t hdr;
                        ul_ulp1_rec_t brec;
                        uint32_t lib_idx = 0xFFFFFFFFu, consumed = 0u;
                        int rv;
                        if (memcmp(fs1.buf + pos, "ULP2", 4u) != 0)
                            break;
                        memcpy(&hdr, fs1.buf + pos, sizeof hdr);
                        memcpy(&brec, fs1.buf + pos + sizeof hdr, sizeof brec);
                        if (hdr.payload_sz > bytes - (pos + sizeof hdr + sizeof brec))
                            break;
                        if (memcmp(brec.magic, "ULP1", 4u) != 0)
                            memcpy(brec.magic, "ULP1", 4u);
                        if (brec.engine >= NENGINES && hdr.engine < NENGINES)
                            brec.engine = hdr.engine;
                        rv = fs1_lib_add_ulp2_ex(fs1.buf + pos, bytes - pos, base, &lib_idx, &consumed);
                        if (consumed == 0u)
                            break;
                        fs1.bank_recs[parsed] = brec;
                        fs1.bank_lib_idx[parsed] = (rv >= 0 && lib_idx < fs1.lib_count) ? (int32_t)lib_idx : -1;
                        parsed++;
                        pos += consumed;
                    }
                    if (parsed > 0u) {
                        fs1.bank_count = (uint16_t)parsed;
                        fs1.bank_open = 1;
                        fs1.bank_cur = 1;
                        str_cpy(fs1.bank_file, base, sizeof fs1.bank_file);
                        (void)fs1_bank_load_idx(0u);
                        ok = 1;
                        str_cpy(msg, "BANK: ", sizeof msg);
                        str_cpy(msg + 6u, base, sizeof msg - 6u);
                        ui_message(msg);
                    }
                }
            }
        } else if (fs1.job_kind == FS1_KIND_MIDI) {
            /* v5.32: non-destructive load into Linear MIDI Library (use SEQ > MIDI>SEQ to export to steps) */
            ul_lmid_host_ensure_bound();
            if (ul_lmid_load(fs1.buf, bytes) == 0) {
                char msg[24];
                ul_lmid_status_t lst;
                const char *base = fs1.job_path;
                const char *q = fs1.job_path;
                ul_lmid_get_status(&lst);
                while (*q) { if (*q == '/') base = q + 1; q++; }
                int si = ul_mlib_add_song(base);
                if (si >= 0) ul_mlib.loaded_song = (uint16_t)si;
                /* v5.41: mirror loaded source defaults into ul_mlib.map[] */
                for (uint32_t ms = 0u; ms < UL_LMID_MAX_SOURCES && ms < ul_lmid.num_sources; ms++) {
                    const ul_lmid_source_t *src = &ul_lmid.sources[ms];
                    ul_mlib.map[ms].dst_mode = src->dst_mode;
                    ul_mlib.map[ms].dst_idx = src->dst_idx;
                    ul_mlib.map[ms].mute = src->mute;
                    ul_mlib.map[ms].solo = src->solo;
                    ul_mlib.map[ms].transpose = src->transpose;
                    ul_mlib.map[ms].valid = 1u;
                    ul_mlib.map[ms].custom_patch = 0u;
                }
                if (ul_mlib.play_on_load) {
                    ul_mlib.play_on_load = 0u;
                    ul_lmid_play();
                }
                ok = 1;
                if (ul_mlib.export_on_load) {
                    uint32_t ex;
                    ul_mlib.export_on_load = 0u;
                    ex = ul_mlib_export_to_seq_ex(1u, 0u, ul_mlib.exp_qdiv, 1u);
                    snprintf(msg, sizeof msg, "IMPORTED %u TRKS", (unsigned)ex);
                } else {
                    snprintf(msg, sizeof msg, "MLIB %uS %uBPM",
                             (unsigned)ul_lmid.num_sources, (unsigned)(lst.cur_bpm_x10 / 10u));
                }
                ui_message(msg);
            }
        } else if (fs1.job_kind == FS1_KIND_PHR) {
            const char *base = fs1.job_path, *q = fs1.job_path;
            while (*q) { if (*q == '/') base = q + 1; q++; }
            ul_usr_phr_cache_blob(base, fs1.buf, bytes);
            if (fs1_unpack_pattern(fs1.buf, bytes, TSEL)) {
                ok = 1;
                ui_message("PHRASE LOADED");
            }
        }
    }
    if (!ok)
        ui_message(rc == FS1_ENOENT ? "FILE NOT FOUND" : "FILE LOAD ERROR");
    fs1.ui_ver++;
    ui.force = 1;
}

/* v5.45: User Pattern Phrases (/data/phrases/<name>.fpt) cached for instant USR preview & load */
#define UL_USR_PHR_MAX   64u
#define UL_USR_PHR_ARENA 65536u
static uint8_t  ul_usr_phr_arena[UL_USR_PHR_ARENA] __attribute__((section(".pool")));
static uint32_t ul_usr_phr_off[UL_USR_PHR_MAX];
static uint32_t ul_usr_phr_len[UL_USR_PHR_MAX];
static char     ul_usr_phr_name[UL_USR_PHR_MAX][UL_PNAME_MAX];
static uint16_t ul_usr_phr_cnt;
static uint32_t ul_usr_phr_arena_used;

static uint32_t ul_usr_phr_count(void) { return (uint32_t)ul_usr_phr_cnt; }
static const char *ul_usr_phr_label(uint32_t idx) { return idx < ul_usr_phr_cnt ? ul_usr_phr_name[idx] : ""; }
static void ul_usr_phr_sync_clear(void) { ul_usr_phr_cnt = 0u; ul_usr_phr_arena_used = 0u; }

static void ul_usr_phr_cache_blob(const char *base_name, const uint8_t *buf, uint32_t bytes)
{
    uint32_t i, slot = 0xFFFFFFFFu;
    char nm[UL_PNAME_MAX];
    if (!base_name || !buf || bytes < 24u || fs1_rd32(buf) != FPT_MAGIC) return;
    str_cpy(nm, base_name, sizeof nm);
    { uint32_t l = fs1_str_len(nm); if (l > 4u && fs1_is_ext_ci(nm, ".fpt")) nm[l - 4u] = 0; }
    for (i = 0u; i < ul_usr_phr_cnt; i++) {
        if (strcmp(ul_usr_phr_name[i], nm) == 0) { slot = i; break; }
    }
    if (slot == 0xFFFFFFFFu) {
        if (ul_usr_phr_cnt >= UL_USR_PHR_MAX || ul_usr_phr_arena_used + bytes > UL_USR_PHR_ARENA) return;
        slot = ul_usr_phr_cnt++;
        ul_usr_phr_off[slot] = ul_usr_phr_arena_used;
        ul_usr_phr_arena_used += bytes;
    } else if (bytes > ul_usr_phr_len[slot]) {
        if (ul_usr_phr_arena_used + bytes > UL_USR_PHR_ARENA) return;
        ul_usr_phr_off[slot] = ul_usr_phr_arena_used;
        ul_usr_phr_arena_used += bytes;
    }
    memcpy(ul_usr_phr_arena + ul_usr_phr_off[slot], buf, bytes);
    ul_usr_phr_len[slot] = bytes;
    str_cpy(ul_usr_phr_name[slot], nm, UL_PNAME_MAX);
}

static int ul_usr_phr_fill_preview(uint32_t idx, step_t *dst, uint16_t *out_len, uint8_t *out_div, uint8_t *out_swg, uint8_t *out_gate)
{
    uint32_t i, used, ver, stride;
    const uint8_t *src;
    uint32_t len, pos = 20u;
    if (idx >= ul_usr_phr_cnt || !dst) return 0;
    src = ul_usr_phr_arena + ul_usr_phr_off[idx];
    len = ul_usr_phr_len[idx];
    if (len < 24u || fs1_rd32(src) != FPT_MAGIC) return 0;
    ver = fs1_rd16(src + 4);
    if (ver != 1u && ver != 2u) return 0;
    stride = (ver == 2u) ? 13u : 11u;
    used = fs1_rd16(src + 6);
    if (20u + used * stride > len) return 0;
    for (i = 0u; i < 128u; i++) step_clear(&dst[i]);
    if (out_len) *out_len = (uint16_t)clamp((int32_t)fs1_rd16(src + 8), 1, 128);
    if (out_div) *out_div = (uint8_t)fs1_rd16(src + 10);
    if (out_swg) *out_swg = (uint8_t)fs1_rd16(src + 14);
    if (out_gate) *out_gate = (ver == 2u) ? src[17] : 75u;
    for (i = 0u; i < used; i++) {
        uint16_t si = fs1_rd16(src + pos);
        pos += 2u;
        if (si < 128u) (void)proj_step_unpack(&dst[si], src + pos);
        pos += 9u;
        if (ver == 2u) pos += 2u;
    }
    return 1;
}

static int ul_usr_phr_load_to_track(track_t *t, uint32_t idx)
{
    if (idx >= ul_usr_phr_cnt || !t) return 0;
    return fs1_unpack_pattern(ul_usr_phr_arena + ul_usr_phr_off[idx], ul_usr_phr_len[idx], t);
}

static void fs1_on_phr_write_done(int rc, uint32_t bytes)
{
    (void)bytes;
    if (rc == FS1_OK) {
        fs1.scanned[FS1_KIND_PHR] = 0u;
        fs1.ui_ver++;
        ui_message("PHRASE SAVED USR");
    } else {
        ui_message("PHRASE SAVE ERR");
    }
    ui.force = 1;
}

static uint8_t ul_phr_pack_buf[16384] __attribute__((section(".pool")));

static int ul_usr_phr_save_track(const track_t *t, const char *name_opt)
{
    char nm[FS1_NAME_LEN];
    uint32_t bytes;
    if (!t) return -1;
    if (name_opt && name_opt[0]) {
        str_cpy(nm, name_opt, sizeof nm);
    } else {
        snprintf(nm, sizeof nm, "PHR_%02u", (unsigned)((ul_usr_phr_cnt + 1u) % 100u));
    }
    bytes = fs1_pack_pattern(ul_phr_pack_buf, (uint32_t)sizeof ul_phr_pack_buf, t);
    if (!bytes) return -1;
    ul_usr_phr_cache_blob(nm, ul_phr_pack_buf, bytes);
    if (fs1.available && !fs1_busy())
        (void)fs1_start_write(FS1_KIND_PHR, nm, ul_phr_pack_buf, bytes, fs1_on_phr_write_done);
    else
        ui_message("PHRASE SAVED (RAM)");
    ui.force = 1;
    return 0;
}

static void fs1_auto_name(uint32_t kind, char *out, uint32_t cap)
{
    static const char *const PFX[FS1_KIND_N] = {"PROJ_", "PAT_", "SONG_", "P600_", "WTAB_", "SAMP_", "PRST_", "TEXT_", "TUN_", "MIDI_", "PHR_"};
    uint32_t n = fs1.count[kind % FS1_KIND_N] + 1u, i = 0;
    const char *p = PFX[kind % FS1_KIND_N];
    if (kind == FS1_KIND_PROJ && proj_name[0]) {
        str_cpy(out, proj_name, cap);
        return;
    }
    while (p[i] && i + 3u < cap) { out[i] = p[i]; i++; }
    if (n > 99u) n = 99u;
    out[i++] = (char)('0' + n / 10u);
    out[i++] = (char)('0' + n % 10u);
    out[i] = 0;
}

static int fs1_ui_avail(void) { return fs1.available != 0; }
static int fs1_ui_bank_open(void) { return fs1.kind == FS1_KIND_PRST && fs1.bank_open != 0u; }
static uint32_t fs1_vrows(uint32_t k)
{
    if (fs1_ui_bank_open()) return 0u;
    if (k == FS1_KIND_PRST || k == FS1_KIND_MIDI) return 2u;
    if (k == FS1_KIND_WTAB || k == FS1_KIND_TXT) return 1u;
    return 0u;
}
static int fs1_ui_is_virtual(uint32_t i)
{
    uint32_t k = fs1.kind % FS1_KIND_N;
    if (fs1_ui_bank_open()) return i == 0u;
    return i < fs1_vrows(k);
}
static uint32_t fs1_ui_kind(void) { return fs1.kind; }
static uint32_t fs1_ui_count(void)
{
    uint32_t k = fs1.kind % FS1_KIND_N;
    if (fs1_ui_bank_open())
        return 1u + (uint32_t)fs1.bank_count;
    return fs1_vrows(k) + (uint32_t)fs1.count[k];
}
static uint32_t fs1_ui_cur(void)
{
    if (fs1_ui_bank_open())
        return fs1.bank_cur;
    return fs1.cursor[fs1.kind % FS1_KIND_N];
}
static const char *fs1_ui_name(uint32_t i)
{
    static char bnm[24];
    uint32_t k = fs1.kind % FS1_KIND_N, j, vr = fs1_vrows(k);
    if (fs1_ui_bank_open()) {
        const ul_ulp1_rec_t *rec;
        if (i == 0u) return "< BACK";
        if (i <= fs1.bank_count) {
            const char *nm = 0;
            if (fs1.bank_open == 2u) {
                rec = &fs1.lib_recs[i - 1u];
                nm = fs1.lib_meta[i - 1u].full_name;
            } else {
                rec = &fs1.bank_recs[i - 1u];
                if (fs1.bank_lib_idx[i - 1u] >= 0 && (uint32_t)fs1.bank_lib_idx[i - 1u] < fs1.lib_count)
                    nm = fs1.lib_meta[fs1.bank_lib_idx[i - 1u]].full_name;
            }
            if (nm && nm[0]) {
                for (j = 0; j < 23u && nm[j]; j++)
                    bnm[j] = nm[j];
            } else {
                for (j = 0; j < 12u && rec->name[j]; j++)
                    bnm[j] = rec->name[j];
            }
            bnm[j] = 0;
            return bnm[0] ? bnm : "PRESET";
        }
        return "+ NEW";
    }
    if (k == FS1_KIND_PRST) {
        if (i == 0u) { snprintf(bnm, sizeof bnm, "[ALL:%u PRST]", fs1.lib_count); return bnm; }
        if (i == 1u) return fs1.sync_active ? "[SYNCING...]" : "[SYNC ALL]";
    } else if (k == FS1_KIND_WTAB) {
        if (i == 0u) { snprintf(bnm, sizeof bnm, "[SYNC:%u WT]", dwv_xcount); return bnm; }
    } else if (k == FS1_KIND_TXT) {
        if (i == 0u) return "[EDIT TEXT]";
    } else if (k == FS1_KIND_MIDI) {
        if (i == 0u) return "[EXP TYPE1.MID]";
        if (i == 1u) return "[EXP SONG.MID]";
    }
    i -= vr;
    return i < fs1.count[k] ? fs1.names[k][i] : "+ NEW";
}
static void fs1_ui_ensure_scan(void)
{
    uint32_t k = fs1.kind % FS1_KIND_N;
    if (fs1.available && !fs1.scanned[k] && !fs1_busy())
        (void)fs1_start_list(k);
}
static void fs1_ui_set_kind(uint32_t k)
{
    fs1.bank_open = 0;
    fs1.kind = (uint8_t)(k % FS1_KIND_N);
    fs1.ui_ver++;
    fs1_ui_ensure_scan();
}
static void fs1_ui_move(int32_t d)
{
    if (fs1_ui_bank_open()) {
        fs1.bank_cur = (uint16_t)clamp((int32_t)fs1.bank_cur + d, 0, (int32_t)fs1.bank_count);
        fs1.ui_ver++;
        return;
    }
    uint32_t k = fs1.kind % FS1_KIND_N;
    int32_t mx = (int32_t)(fs1_vrows(k) + fs1.count[k]);
    fs1.cursor[k] = (uint16_t)clamp((int32_t)fs1.cursor[k] + d, 0, mx);
    fs1.ui_ver++;
}
static uint32_t fs1_ui_sig(void)
{
    uint32_t k = fs1.kind % FS1_KIND_N;
    uint32_t cur = fs1_ui_bank_open() ? fs1.bank_cur : fs1.cursor[k];
    uint32_t cnt = fs1_ui_bank_open() ? (uint32_t)fs1.bank_count : (uint32_t)fs1.count[k];
    return (fs1.ui_ver + 1u) * 2654435761u ^ ((uint32_t)fs1.available << 24) ^ ((uint32_t)fs1.ready << 23) ^
           ((uint32_t)fs1.job << 16) ^ ((uint32_t)k << 12) ^ (cur << 6) ^ cnt ^
           ((uint32_t)fs1.bank_open << 20) ^ ((uint32_t)fs1.lib_count << 3) ^ ((uint32_t)dwv_xcount << 1);
}

static int fs1_save_named(uint32_t kind, const char *name)
{
    uint32_t bytes = 0;
    char nm[FS1_NAME_LEN];
    kind %= FS1_KIND_N;
    if (!fs1.available) { ui_message("NO /data FOLDER"); return FS1_ENOFOLDER; }
    if (fs1.job == FS1_JOB_MKDIR) {
        fs1_queue_boot_op(1u, kind, name);
        return 1;
    }
    if (fs1_busy()) { ui_message("DISK BUSY"); return FS1_EBUSY; }
    if (transport_busy()) { ui_message("STOP TO SAVE"); return 1; }
    if (name && name[0])
        str_cpy(nm, name, sizeof nm);
    else
        fs1_auto_name(kind, nm, sizeof nm);
    if (kind == FS1_KIND_PROJ) {
        if (fs1_is_ext_ci(nm, ".f12")) {
            bytes = proj_save_f12(fs1.buf, FS1_BUF_CAP);
        } else {
            project_capture(&proj_scratch);
            str_cpy(proj_scratch.name, nm, PROJ_NAME_LEN);
            if (!proj_pack(&proj_wire, &proj_scratch))
                return 2;
            bytes = proj_store_bytes(&proj_wire);
            if (bytes > FS1_BUF_CAP) return 2;
            memcpy(fs1.buf, &proj_wire, bytes);
        }
    } else if (kind == FS1_KIND_PAT) {
        bytes = fs1_pack_pattern(fs1.buf, FS1_BUF_CAP, TSEL);
    } else if (kind == FS1_KIND_SONG) {
        bytes = fs1_pack_song(fs1.buf, FS1_BUF_CAP);
    } else if (kind == FS1_KIND_P600 && fs1_p600_export_fn) {
        bytes = fs1_p600_export_fn(fs1.buf, FS1_BUF_CAP);
    } else if (kind == FS1_KIND_WTAB) {
        uint32_t slot = (TSEL->eng_req % NENGINES == ENGI_DWAVE && (uint32_t)TSEL->p[P_E0] >= DWV_NTF)
                      ? ((uint32_t)TSEL->p[P_E0] - DWV_NTF) % DWV_NU : 0u;
        if (dwv_used & (1u << slot)) {
            bytes = (uint32_t)sizeof(dwv_wt_obj_t);
            if (bytes <= FS1_BUF_CAP)
                memcpy(fs1.buf, &dwv_utab[slot], bytes);
            else
                bytes = 0u;
        }
    } else if (kind == FS1_KIND_SMP) {
        uint32_t slot = (TSEL->eng_req % NENGINES == ENGI_GRNSM &&
                         TSEL->p[P_E1] >= 8 && TSEL->p[P_E1] < 8 + (int32_t)UL_USR_SMP_SLOTS)
                      ? ((uint32_t)TSEL->p[P_E1] - 8u) % UL_USR_SMP_SLOTS : 0u;
        if (!ul_usr_meta[slot].loaded && TSEL->eng_req % NENGINES == ENGI_GRNSM &&
            (TSEL->p[P_E0] == GRM_LIVEIN || TSEL->p[P_E1] == 7)) {
            (void)ul_usr_capture_livein(slot, trk_index(TSEL), nm);
        } else if (!ul_usr_meta[slot].loaded) {
            uint32_t k;
            for (k = 0u; k < UL_USR_SMP_SLOTS; k++)
                if (ul_usr_meta[k].loaded) { slot = k; break; }
        }
        bytes = ul_usr_export_wav(slot, fs1.buf, FS1_BUF_CAP);
    } else if (kind == FS1_KIND_PRST) {
        if (fs1_is_ext_ci(nm, ".u3p")) {
            bytes = ulp3_build_from_track_mask(parts_on_mask(), 0, nm, 0, 0, 0, fs1.buf, FS1_BUF_CAP);
        } else {
            ul_ulp1_rec_t rec;
            bytes = ul_ulp1_pack(TSEL, nm, &rec);
            if (bytes + 68u <= FS1_BUF_CAP) {
                memcpy(fs1.buf, &rec, bytes);
                if (TSEL->eng_req % NENGINES == ENGI_VOXSING) {
                    uint32_t ti = trk_index(TSEL) % NTRK;
                    uint8_t *tx = fs1.buf + bytes;
                    uint32_t tlen = (uint32_t)str_len(ul_sing_cfg[ti].text);
                    if (tlen > UL_SING_TXT_MAX) tlen = UL_SING_TXT_MAX;
                    tx[0] = 'S'; tx[1] = 'G'; tx[2] = 'T'; tx[3] = 'X';
                    tx[4] = ul_sing_cfg[ti].lang;
                    tx[5] = ul_sing_cfg[ti].adv_mode;
                    tx[6] = ul_sing_cfg[ti].speed;
                    tx[7] = (uint8_t)tlen;
                    memset(tx + 8u, 0, UL_SING_TXT_MAX);
                    memcpy(tx + 8u, ul_sing_cfg[ti].text, tlen);
                    bytes += 68u;
                }
            } else {
                bytes = 0u;
            }
        }
    } else if (kind == FS1_KIND_TXT) {
        uint32_t ti = trk_index(TSEL) % NTRK;
        ul_sing_ensure_default(ti);
        bytes = (uint32_t)str_len(ul_sing_cfg[ti].text);
        if (bytes > 0u && bytes <= FS1_BUF_CAP)
            memcpy(fs1.buf, ul_sing_cfg[ti].text, bytes);
        else
            bytes = 0u;
    } else if (kind == FS1_KIND_TUN) {
        uint32_t ti = trk_index(TSEL) % NTRK;
        uint32_t ms = ts_cfg.trk[ti].micro_scl;
        char *dst = (char *)fs1.buf;
        int nout = 0;
        if (ms >= TS_MICRO_COUNT + 2u && (ms - (TS_MICRO_COUNT + 2u)) < ul_scala_count()) {
            const ul_scala_scale_t *s = &ul_scala_bank[ms - (TS_MICRO_COUNT + 2u)];
            uint32_t j;
            nout = snprintf(dst, FS1_BUF_CAP, "! %s\n%s\n%u\n!\n", nm, s->name, (unsigned)s->count);
            for (j = 1u; j <= (uint32_t)s->count && nout > 0 && (uint32_t)nout + 24u < FS1_BUF_CAP; j++) {
                int32_t c100 = s->pitch[j];
                nout += snprintf(dst + nout, FS1_BUF_CAP - (uint32_t)nout, "%d.%02d\n",
                                 (int)(c100 / 100), (int)(c100 < 0 ? -(c100 % 100) : (c100 % 100)));
            }
        } else {
            uint32_t j;
            nout = snprintf(dst, FS1_BUF_CAP, "! %s\nUser 12-Tone Export\n12\n!\n", nm);
            for (j = 1u; j <= 12u && nout > 0 && (uint32_t)nout + 24u < FS1_BUF_CAP; j++) {
                int32_t c100 = (int32_t)j * 10000 + (int32_t)ts_cfg.user_scale_c10[j % 12u] * 10;
                nout += snprintf(dst + nout, FS1_BUF_CAP - (uint32_t)nout, "%d.%02d\n",
                                 (int)(c100 / 100), (int)(c100 < 0 ? -(c100 % 100) : (c100 % 100)));
            }
        }
        bytes = nout > 0 ? (uint32_t)nout : 0u;
    } else if (kind == FS1_KIND_MIDI) {
        ul_smf_export_opts_t eopts;
        ul_smf_export_info_t einfo;
        ul_smf_export_defaults(&eopts);
        if (nm[0] == 'S' && nm[1] == 'O' && nm[2] == 'N' && nm[3] == 'G' && nm[4] == '_' && chain_config.count > 0u)
            eopts.scope = 1u;
        bytes = ul_smf_export(fs1.buf, FS1_BUF_CAP, &eopts, &einfo);
    }
    if (!bytes) {
        ui_message(kind == FS1_KIND_P600 ? "P600 NOT LOADED" : "NOTHING TO SAVE");
        return 2;
    }
    return fs1_start_write(kind, nm, fs1.buf, bytes, fs1_on_write_done);
}

static int fs1_ui_load_cur(void)
{
    if (fs1_ui_bank_open()) {
        if (chain_busy()) { ui_message("STOP TO LOAD"); return 1; }
        if (fs1.bank_cur == 0u) {
            fs1_bank_close();
            ui_message("BANK CLOSED");
            return 0;
        }
        return fs1_bank_load_idx((uint32_t)fs1.bank_cur - 1u) ? 0 : 1;
    }
    uint32_t k = fs1.kind % FS1_KIND_N, c = fs1.cursor[k], vr = fs1_vrows(k);
    if (!fs1.available) { ui_message("NO /data FOLDER"); return FS1_ENOFOLDER; }
    if (k == FS1_KIND_PRST && c == 0u) {
        if (!fs1.lib_count) {
            fs1_sync_start(1);
            ui_message("SYNCING LIBRARY");
            return 0;
        }
        if (chain_busy()) { ui_message("STOP TO LOAD"); return 1; }
        fs1.bank_open = 2u;
        fs1.bank_count = fs1.lib_count;
        fs1.bank_cur = 1u;
        (void)fs1_bank_load_idx(0u);
        return 0;
    }
    if ((k == FS1_KIND_PRST && c == 1u) || (k == FS1_KIND_WTAB && c == 0u)) {
        fs1_sync_start(1);
        ui_message("SYNCING /data...");
        return 0;
    }
    if (k == FS1_KIND_TXT && c == 0u) {
        name_open(NK_SING_EDIT, song.sel);
        return 0;
    }
    if (k == FS1_KIND_MIDI && c == 0u) {
        int r = fs1_save_named(FS1_KIND_MIDI, 0);
        return r > 0 ? 0 : r;
    }
    if (k == FS1_KIND_MIDI && c == 1u) {
        char snm[FS1_NAME_LEN];
        uint32_t n = fs1.count[FS1_KIND_MIDI] + 1u;
        if (n > 99u) n = 99u;
        snprintf(snm, sizeof snm, "SONG_%02u", (unsigned)n);
        int r = fs1_save_named(FS1_KIND_MIDI, snm);
        return r > 0 ? 0 : r;
    }
    if (fs1_busy()) { ui_message("DISK BUSY"); return FS1_EBUSY; }
    if (c < vr || (c - vr) >= fs1.count[k]) { ui_message("PICK A FILE"); return 1; }
    if (chain_busy()) { ui_message("STOP TO LOAD"); return 1; }
    return fs1_start_read(k, fs1.names[k][c - vr], fs1_on_read_done);
}

static int fs1_ui_delete_cur(void)
{
    if (fs1_ui_bank_open()) { ui_message("CLOSE BANK FIRST"); return 1; }
    uint32_t k = fs1.kind % FS1_KIND_N, c = fs1.cursor[k], vr = fs1_vrows(k);
    if (!fs1.available) { ui_message("NO /data FOLDER"); return FS1_ENOFOLDER; }
    if (fs1_busy()) { ui_message("DISK BUSY"); return FS1_EBUSY; }
    if (c < vr || (c - vr) >= fs1.count[k]) { ui_message("PICK A FILE"); return 1; }
    return fs1_start_delete(k, fs1.names[k][c - vr], fs1_on_delete_done);
}
#endif
