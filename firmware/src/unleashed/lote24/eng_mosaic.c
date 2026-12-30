/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Felucca Unleashed Contributors
 *
 * #68 MOSAIC v2 (ENG_MOSAIC, ENGI_MOSAIC = 68u) — Thin Felucca adapter delegating
 * pure C11 corpus analysis & synthesis to firmware/src/fl_orig/kernels/mosaic_kernel.h. */
#ifndef UNLEASHED_ENG_MOSAIC_C
#define UNLEASHED_ENG_MOSAIC_C

#include "../dsp_float.h"
#include "../ul_vapro_wdf.h"
#include "../ul_dsp_compat.h"
#include "ul_mosaic_vis.h"
#include "../../fl_orig/kernels/mosaic_kernel.h"

#undef  N_MOSAIC_PRESETS
#define N_MOSAIC_PRESETS   32u

#define MOSAIC_POLY        FL_MOSAIC_POLY
#define MOSAIC_VOX_GRAINS  FL_MOSAIC_VOX_GRAINS
#define MOSAIC_BANKS       FL_MOSAIC_BANKS
#define MOSAIC_ATOMS       MOSAIC_ATOMS_N
#define MOSAIC_SC_RING_LEN FL_MOSAIC_SC_RING_LEN
#define MOSAIC_ATOM_LEN    FL_MOSAIC_ATOM_LEN

#define MOSAIC_BANK_ABYSS  FL_MOSAIC_BANK_ABYSS
#define MOSAIC_BANK_CHITIN FL_MOSAIC_BANK_CHITIN

#define MOSAIC_ABYSS       11u
#define MOSAIC_CHITIN      12u
#define MOSAIC_SC_TRK      13u
#define MOSAIC_V2_SRC_N    14u

static const char *const N_MOSAIC_V2_SRC[MOSAIC_V2_SRC_N] = {
    "VOCAL CHOP", "GLASS BELL", "ACOUST PLK", "BRASS BITE",
    "INDUST MTL", "TAPE FIELD", "LIVE AIN",
    "USR1", "USR2", "USR3", "USR4",
    "ABYSS FLD", "CHITIN MT", "SC TRK"
};

typedef fl_mosaic_atom_t  mosaic_atom_t;
typedef fl_mosaic_grain_t mosaic_grain_t;
typedef fl_mosaic_voice_t mosaic_vst_t;
typedef fl_mosaic_mem_t   mosaic_mem_t;

#ifdef ENG_MEM_FITS
ENG_MEM_FITS("MOSAIC", sizeof(mosaic_mem_t));
#else
_Static_assert(sizeof(mosaic_mem_t) <= 34816u, "MOSAIC state over ENG_MEM_PART");
#endif

static int16_t       mosaic_bank_pcm[MOSAIC_BANKS][MOSAIC_ATOMS * MOSAIC_ATOM_LEN] UL_MOSAIC_POOL;
static mosaic_atom_t mosaic_bank_atoms[MOSAIC_BANKS][MOSAIC_ATOMS] UL_MOSAIC_POOL;
static uint8_t       mosaic_corpus_ready UL_MOSAIC_POOL;

#ifdef UL_AIN_LEN
static mosaic_atom_t mosaic_live_atoms[UL_VIS_NTRK][MOSAIC_ATOMS] UL_MOSAIC_POOL;
static uint8_t       mosaic_live_ready[UL_VIS_NTRK] UL_MOSAIC_POOL;
static uint8_t       mosaic_live_src_is_sc[UL_VIS_NTRK] UL_MOSAIC_POOL;
#endif

#ifdef UL_USR_SMP_SLOTS
static mosaic_atom_t mosaic_usr_atoms[UL_USR_SMP_SLOTS][MOSAIC_ATOMS] UL_MOSAIC_POOL;
static uint32_t      mosaic_usr_sig[UL_USR_SMP_SLOTS] UL_MOSAIC_POOL;
#endif

static inline const fl_mosaic_embed_index_t *mosaic_embed_ptr(void)
{
#ifdef UNLEASHED_UL_MOSAIC_EMBED_H
    return &ul_mosaic_embed;
#else
    return NULL;
#endif
}

static inline void mosaic_fill_in(const track_t *t, const voice_t *v, const vmod_t *m, fl_orig_voice_in_t *in)
{
    uint32_t k;
    in->sample_rate = (float)FS;
    in->freq_hz     = 0.0f;
    in->pitch_mul   = 1.0f;
    in->vel         = (float)clamp(v->vel ? v->vel : 100, 1, 127) * (1.0f / 127.0f);
    in->vel_raw     = (float)clamp(v->vel ? v->vel : 100, 1, 127);
    in->aftertouch  = (float)clamp((int32_t)t->at, 0, 127) * (1.0f / 127.0f);
    in->mod_cutoff  = m ? m->cutoff : 0;
    in->mod_timbre  = m ? m->shape : (64 << 8);
    in->env_amp_q15 = m ? m->envq15 : 32767;
    for (k = 0u; k < 8u; k++) {
        in->p[k] = t->p[P_E0 + k];
    }
    in->note       = v->note;
    in->preset_idx = t->preset;
    in->gate       = (uint8_t)(v->gate ? 1u : 0u);
    in->pad_       = 0u;
}

static void mosaic_flush_glog(uint32_t ti, uint32_t vi, const fl_mosaic_grain_log_t *glog)
{
    if (!glog || glog->count == 0u || vi >= 4u) {
        return;
    }
    ul_mosaic_vis_t *mv = &ul_mosaic_vis[ti % UL_VIS_NTRK];
    uint32_t k;
    for (k = 0u; k < glog->count; k++) {
        uint32_t wr = mv->ring_wr & (MOSAIC_VIS_GRAINS - 1u);
        mv->grains[wr].x_cent   = glog->x_cent[k];
        mv->grains[wr].y_f0     = glog->y_f0[k];
        mv->grains[wr].env      = 1.0f;
        mv->grains[wr].atom_idx = glog->atom_idx[k];
        mv->grains[wr].active   = 1u;
        mv->ring_wr = (uint8_t)((wr + 1u) & (MOSAIC_VIS_GRAINS - 1u));
    }
}

static void mosaic_ensure_corpus(void)
{
    uint32_t b;
    if (mosaic_corpus_ready) {
        return;
    }
    for (b = 0u; b < MOSAIC_BANKS; b++) {
        fl_mosaic_synth_bank(b, mosaic_bank_pcm[b], mosaic_bank_atoms[b], (float)FS);
    }
    mosaic_corpus_ready = 1u;
}

static void mosaic_refresh_sc_atoms(mosaic_mem_t *mm)
{
    uint32_t w_base = (uint32_t)mm->sc_w;
    uint32_t step = MOSAIC_SC_RING_LEN / MOSAIC_ATOMS;
    uint32_t slice_len = 256u;
    uint32_t a;
    for (a = 0u; a < MOSAIC_ATOMS; a++) {
        uint32_t off = (w_base - MOSAIC_SC_RING_LEN + a * step) & (MOSAIC_SC_RING_LEN - 1u);
        fl_mosaic_analyze_slice(mm->sc_ring, MOSAIC_SC_RING_LEN - 1u, off, (uint16_t)slice_len,
                                (float)FS, &mm->sc_atoms[a]);
    }
    mm->sc_atoms_ready = 1u;
}

#if FELUCCA_UNLEASHED
static void mosaic_ingest_sidechain(mosaic_mem_t *mm, uint32_t ti, uint32_t n)
{
    uint32_t i;
    float sum_sq = 0.0f;
    uint32_t zc = 0u;
    float prev_x = 0.0f;
    uint32_t cnt = (n > 0u && n <= CTL) ? n : CTL;
    int32_t blk_i16[CTL];

    for (i = 0u; i < cnt; i++) {
        float x = flm_clampf(ul_sc_read_sample(ti, 0u, i), -1.0f, 1.0f);
        int32_t si = (int32_t)(x * 32767.0f);
        if (si > 32767) {
            si = 32767;
        }
        if (si < -32767) {
            si = -32767;
        }
        blk_i16[i] = si;
        mm->sc_ring[mm->sc_w] = (int16_t)si;
        mm->sc_w = (uint16_t)((mm->sc_w + 1u) & (MOSAIC_SC_RING_LEN - 1u));
        sum_sq += x * x;
        if (i > 0u && ((x >= 0.0f && prev_x < 0.0f) || (x < 0.0f && prev_x >= 0.0f))) {
            zc++;
        }
        prev_x = x;
    }

    {
        float rms = flm_sqrtf(sum_sq / (float)cnt);
        float zcr = flm_clampf((float)zc / ((float)cnt * 0.40f), 0.0f, 1.0f);
        float prev_env = mm->sc_env;
        float att_k = 1.0f - flm_expf(-(float)cnt / (0.004f * (float)FS));
        float rel_k = 1.0f - flm_expf(-(float)cnt / (0.065f * (float)FS));

        if (mm->sc_samples_seen < 256u && rms > 0.002f) {
            uint32_t k;
            for (k = 0u; k < MOSAIC_SC_RING_LEN; k++) {
                mm->sc_ring[k] = (int16_t)blk_i16[k % cnt];
            }
        }
        mm->sc_samples_seen += cnt;

        mm->sc_env += (rms > mm->sc_env ? att_k : rel_k) * (rms - mm->sc_env);
        mm->sc_rms = rms;
        mm->sc_zcr = zcr;
        if (rms > 0.006f) {
            mm->sc_zcr_sm += 0.28f * (zcr - mm->sc_zcr_sm);
        }
        mm->sc_transient = (rms > prev_env * 1.45f && rms > 0.025f) ? 1.0f : (mm->sc_transient * 0.65f);
        mm->sc_active = (mm->sc_env > 0.008f || rms > 0.008f) ? 1u : 0u;

        mm->sc_block_tick++;
        if (!mm->sc_atoms_ready || (mm->sc_active && ((mm->sc_block_tick & 15u) == 1u || mm->sc_transient >= 0.90f))) {
            mosaic_refresh_sc_atoms(mm);
        }
    }
}
#endif

#ifdef UL_AIN_LEN
static void mosaic_refresh_live_atoms(uint32_t ti)
{
    uint32_t p = ti % UL_VIS_NTRK;
    uint32_t w_base = ul_ain_w;
    uint32_t step = UL_AIN_LEN / MOSAIC_ATOMS;
    uint32_t slice_len = 256u;
    uint32_t a;
    uint32_t valid_cnt = 0u;
    if (slice_len > UL_AIN_LEN) {
        slice_len = UL_AIN_LEN;
    }
    for (a = 0u; a < MOSAIC_ATOMS; a++) {
        uint32_t off = (w_base - UL_AIN_LEN + a * step) & (UL_AIN_LEN - 1u);
        fl_mosaic_analyze_slice(ul_ain_ring, UL_AIN_LEN - 1u, off, (uint16_t)slice_len,
                                (float)FS, &mosaic_live_atoms[p][a]);
        if (mosaic_live_atoms[p][a].valid) {
            valid_cnt++;
        }
    }
    mosaic_live_src_is_sc[p] = 0u;

#if FELUCCA_UNLEASHED
    if (valid_cnt < 4u) {
        mosaic_mem_t *mm = (mosaic_mem_t *)ENG_MEM(ti % NPART);
        if (mm->sc_samples_seen == 0u) {
            mosaic_ingest_sidechain(mm, ti, CTL);
        }
        if (mm->sc_samples_seen > 0u) {
            uint32_t sc_step = MOSAIC_SC_RING_LEN / MOSAIC_ATOMS;
            uint32_t sc_w = (uint32_t)mm->sc_w;
            uint32_t sc_valid = 0u;
            for (a = 0u; a < MOSAIC_ATOMS; a++) {
                uint32_t off = (sc_w - MOSAIC_SC_RING_LEN + a * sc_step) & (MOSAIC_SC_RING_LEN - 1u);
                fl_mosaic_analyze_slice(mm->sc_ring, MOSAIC_SC_RING_LEN - 1u, off, (uint16_t)slice_len,
                                        (float)FS, &mosaic_live_atoms[p][a]);
                if (mosaic_live_atoms[p][a].valid) {
                    sc_valid++;
                }
            }
            if (sc_valid >= 4u) {
                mosaic_live_src_is_sc[p] = 1u;
            }
        }
    }
#endif
    mosaic_live_ready[p] = 1u;
}
#endif

#ifdef UL_USR_SMP_SLOTS
static void mosaic_ensure_usr_atoms(uint32_t slot)
{
    uint32_t s = slot % UL_USR_SMP_SLOTS;
    const ul_usr_meta_t *um = &ul_usr_meta[s];
    uint32_t sig;
    uint32_t a;
    if (!um->loaded || um->len < 64u) {
        return;
    }
    sig = um->len ^ um->sr_hz ^ (uint32_t)(um->root16 << 8) ^ 0xA55Au;
    if (mosaic_usr_sig[s] == sig) {
        return;
    }

    {
        uint32_t slice_len = (um->len >= 512u) ? 512u : um->len;
        uint32_t span = (um->len > slice_len) ? (um->len - slice_len) : 1u;
        for (a = 0u; a < MOSAIC_ATOMS; a++) {
            uint32_t off = (uint32_t)(((uint64_t)a * span) / (MOSAIC_ATOMS - 1u));
            fl_mosaic_analyze_slice(ul_usr_pcm[s], 0u, off, (uint16_t)slice_len,
                                    (float)FS, &mosaic_usr_atoms[s][a]);
        }
    }
    mosaic_usr_sig[s] = sig;
}
#endif

static uint8_t mosaic_resolve_corpus(uint32_t ti, uint32_t src_req,
                                     const int16_t **out_pcm, uint32_t *out_mask,
                                     const mosaic_atom_t **out_atoms, const char **out_label)
{
    uint32_t p = ti % UL_VIS_NTRK;
    mosaic_mem_t *mm = (mosaic_mem_t *)ENG_MEM(ti % NPART);
    mosaic_ensure_corpus();

    if (src_req == MOSAIC_ABYSS) {
        *out_pcm = mosaic_bank_pcm[MOSAIC_BANK_ABYSS];
        *out_mask = 0u;
        *out_atoms = mosaic_bank_atoms[MOSAIC_BANK_ABYSS];
        *out_label = N_MOSAIC_V2_SRC[MOSAIC_ABYSS];
        return MOSAIC_BANK_ABYSS;
    }

    if (src_req == MOSAIC_CHITIN) {
        *out_pcm = mosaic_bank_pcm[MOSAIC_BANK_CHITIN];
        *out_mask = 0u;
        *out_atoms = mosaic_bank_atoms[MOSAIC_BANK_CHITIN];
        *out_label = N_MOSAIC_V2_SRC[MOSAIC_CHITIN];
        return MOSAIC_BANK_CHITIN;
    }

    if (src_req == MOSAIC_SC_TRK) {
        uint32_t valid_cnt = 0u, a;
        if (!mm->sc_atoms_ready) {
            mosaic_refresh_sc_atoms(mm);
        }
        for (a = 0u; a < MOSAIC_ATOMS; a++) {
            if (mm->sc_atoms[a].valid) {
                valid_cnt++;
            }
        }
        if (valid_cnt >= 4u) {
            *out_pcm = mm->sc_ring;
            *out_mask = MOSAIC_SC_RING_LEN - 1u;
            *out_atoms = mm->sc_atoms;
            *out_label = N_MOSAIC_V2_SRC[MOSAIC_SC_TRK];
            return (uint8_t)MOSAIC_SC_TRK;
        }
        *out_pcm = mosaic_bank_pcm[MOSAIC_BANK_CHITIN];
        *out_mask = 0u;
        *out_atoms = mosaic_bank_atoms[MOSAIC_BANK_CHITIN];
        *out_label = N_MOSAIC_V2_SRC[MOSAIC_SC_TRK];
        return MOSAIC_BANK_CHITIN;
    }

#ifdef UL_AIN_LEN
    if (src_req == MOSAIC_LIVE_AIN) {
        if (!mosaic_live_ready[p]) {
            mosaic_refresh_live_atoms(ti);
        }
        {
            uint32_t valid_cnt = 0u, a;
            for (a = 0u; a < MOSAIC_ATOMS; a++) {
                if (mosaic_live_atoms[p][a].valid) {
                    valid_cnt++;
                }
            }
            if (valid_cnt >= 4u) {
                if (mosaic_live_src_is_sc[p]) {
                    *out_pcm = mm->sc_ring;
                    *out_mask = MOSAIC_SC_RING_LEN - 1u;
                } else {
                    *out_pcm = ul_ain_ring;
                    *out_mask = UL_AIN_LEN - 1u;
                }
                *out_atoms = mosaic_live_atoms[p];
                *out_label = N_MOSAIC_V2_SRC[MOSAIC_LIVE_AIN];
                return MOSAIC_LIVE_AIN;
            }
        }
        *out_pcm = mosaic_bank_pcm[MOSAIC_TAPE];
        *out_mask = 0u;
        *out_atoms = mosaic_bank_atoms[MOSAIC_TAPE];
        *out_label = N_MOSAIC_V2_SRC[MOSAIC_LIVE_AIN];
        return MOSAIC_TAPE;
    }
#endif

#ifdef UL_USR_SMP_SLOTS
    if (src_req >= MOSAIC_USR1 && src_req < MOSAIC_USR1 + UL_USR_SMP_SLOTS) {
        uint32_t slot = src_req - MOSAIC_USR1;
        if (ul_usr_meta[slot].loaded && ul_usr_meta[slot].len >= 64u) {
            mosaic_ensure_usr_atoms(slot);
            *out_pcm = ul_usr_pcm[slot];
            *out_mask = 0u;
            *out_atoms = mosaic_usr_atoms[slot];
            *out_label = ul_usr_meta[slot].name[0] ? ul_usr_meta[slot].name : N_MOSAIC_V2_SRC[src_req];
            return (uint8_t)src_req;
        }
        {
            uint32_t fb = slot % MOSAIC_BANKS;
            *out_pcm = mosaic_bank_pcm[fb];
            *out_mask = 0u;
            *out_atoms = mosaic_bank_atoms[fb];
            *out_label = N_MOSAIC_V2_SRC[src_req];
            return (uint8_t)fb;
        }
    }
#endif

    {
        uint32_t b = (src_req <= MOSAIC_TAPE) ? src_req : (src_req % MOSAIC_BANKS);
        *out_pcm = mosaic_bank_pcm[b];
        *out_mask = 0u;
        *out_atoms = mosaic_bank_atoms[b];
        *out_label = N_MOSAIC_V2_SRC[b];
        return (uint8_t)b;
    }
}

static void mosaic_note_on(track_t *t, voice_t *v)
{
    uint32_t p = (uint32_t)(t - trk) % NPART;
    uint32_t vi = (uint32_t)(v - t->v);
    mosaic_mem_t *mm = (mosaic_mem_t *)ENG_MEM(p);
    const int16_t *pcm = 0;
    const mosaic_atom_t *atoms = 0;
    const char *src_lbl = 0;
    uint32_t mask = 0u;
    uint32_t src_req, lock_m;
    uint8_t bank_src;
    fl_orig_voice_in_t in;
    fl_mosaic_grain_log_t glog;

    if (vi >= MOSAIC_POLY) {
        return;
    }
    mosaic_ensure_corpus();
    src_req = (uint32_t)clamp(t->p[P_E0], 0, (int)MOSAIC_V2_SRC_N - 1);
    lock_m  = (uint32_t)clamp(t->p[P_E6], 0, MOSAIC_LOCK_N - 1);

#if FELUCCA_UNLEASHED
    if (mm->sc_samples_seen == 0u || src_req == MOSAIC_SC_TRK || src_req == MOSAIC_LIVE_AIN) {
        mosaic_ingest_sidechain(mm, p, CTL);
    }
#endif

    bank_src = mosaic_resolve_corpus(p, src_req, &pcm, &mask, &atoms, &src_lbl);
    (void)pcm;
    (void)mask;
    (void)src_lbl;
    mosaic_fill_in(t, v, NULL, &in);
    glog.count = 0u;
    fl_mosaic_note_on(&mm->v[vi], atoms, mosaic_embed_ptr(), &in, v->age, p, vi, bank_src, &glog);
    mosaic_flush_glog(p, vi, &glog);

    if (vi == 0u) {
        ul_mosaic_vis_t *mv = &ul_mosaic_vis[p % UL_VIS_NTRK];
        uint32_t a;
        mv->src_id = (uint8_t)src_req;
        mv->lock_mode = (uint8_t)lock_m;
        mv->active = 1u;
        for (a = 0u; a < MOSAIC_ATOMS; a++) {
            mv->atom_x[a] = (uint8_t)(flm_clampf(atoms[a].cent, 0.0f, 1.0f) * 255.0f + 0.5f);
            mv->atom_y[a] = (uint8_t)(flm_clampf(atoms[a].f0_est, 0.0f, 1.0f) * 255.0f + 0.5f);
        }
        mv->atoms_ready = 1u;
    }
}

static void mosaic_render_f32(track_t *t, voice_t *v, float *out_l, float *out_r, uint32_t n, const vmod_t *m)
{
    uint32_t ti = (uint32_t)(t - trk) % NPART;
    uint32_t vi = (uint32_t)(v - t->v);
    mosaic_mem_t *mm = (mosaic_mem_t *)ENG_MEM(ti);
    mosaic_vst_t *vs;
    const int16_t *p = t->p;
    uint32_t vis_leader = 0u;
    uint32_t src_req, lock_m, base_inc;
    const int16_t *pcm = 0;
    uint32_t mask = 0u;
    const mosaic_atom_t *atoms = 0;
    const char *src_lbl = 0;
    uint8_t bank_src;
    float mod_x, mod_y, fine_mul, f_target, amp0, amp1, atom_len_ms, dens01, rad01;
    float sc_env = 0.0f, sc_zcr_sm = 0.0f, sc_transient = 0.0f;
    int sc_force_follow = 0;
    fl_orig_voice_in_t in;
    fl_mosaic_grain_log_t glog;

    if (!out_l || !out_r || vi >= MOSAIC_POLY || n == 0u || n > CTL) {
        return;
    }
    vs = &mm->v[vi];
    if (!vs->inited) {
        mosaic_note_on(t, v);
    }

    while (vis_leader < MOSAIC_POLY && !t->v[vis_leader].active) {
        vis_leader++;
    }
    if (vis_leader >= MOSAIC_POLY) {
        vis_leader = 0u;
    }

    src_req     = (uint32_t)clamp(p[P_E0], 0, (int)MOSAIC_V2_SRC_N - 1);
    lock_m      = (uint32_t)clamp(p[P_E6], 0, MOSAIC_LOCK_N - 1);
    atom_len_ms = 15.0f + 60.0f * ((float)clamp(p[P_E3], 0, 127) * (1.0f / 127.0f));
    dens01      = (float)clamp(p[P_E4], 0, 127) * (1.0f / 127.0f);
    rad01       = (float)clamp(p[P_E5], 0, 127) * (1.0f / 127.0f);

    if (vi == vis_leader) {
#if FELUCCA_UNLEASHED
        mosaic_ingest_sidechain(mm, ti, n);
#endif
#ifdef UL_AIN_LEN
        if (src_req == MOSAIC_LIVE_AIN) {
            mm->live_scan_tick++;
            if ((mm->live_scan_tick & 63u) == 1u) {
                mosaic_refresh_live_atoms(ti);
            }
        }
#endif
    }

    bank_src = mosaic_resolve_corpus(ti, src_req, &pcm, &mask, &atoms, &src_lbl);
    base_inc = (m && m->inc) ? m->inc : 1u;
    fine_mul = m ? (1.0f + (float)m->fine * (1.0f / 4096.0f)) : 1.0f;
    f_target = flm_clampf((float)base_inc * (1.0f / 4294967296.0f) * fine_mul * (float)FS, 27.5f, 8000.0f);
    mod_x    = m ? (float)m->cutoff * (0.45f / 16384.0f) : 0.0f;
    mod_y    = m ? (float)(m->shape - (64 << 8)) * (0.45f / 16384.0f) : 0.0f;
    amp0     = m ? ((float)m->amp0 * (1.0f / 32768.0f)) : 1.0f;
    amp1     = m ? ((float)m->amp1 * (1.0f / 32768.0f)) : 1.0f;

#if FELUCCA_UNLEASHED
    sc_env          = mm->sc_env;
    sc_zcr_sm       = mm->sc_zcr_sm;
    sc_transient    = mm->sc_transient;
    sc_force_follow = (src_req == MOSAIC_LIVE_AIN || src_req == MOSAIC_SC_TRK) ? 1 : 0;
#endif

    mosaic_fill_in(t, v, m, &in);
    glog.count = 0u;
    fl_mosaic_render_core(vs, pcm, mask, atoms, mosaic_embed_ptr(), bank_src, &in,
                          f_target, mod_x, mod_y, amp0, amp1,
                          sc_env, sc_zcr_sm, sc_transient, sc_force_follow,
                          vi, out_l, out_r, n, &glog);
    mosaic_flush_glog(ti, vi, &glog);

    if (vi == vis_leader) {
        ul_mosaic_vis_t *mv = &ul_mosaic_vis[ti % UL_VIS_NTRK];
        uint32_t act_cnt = 0u;
        uint32_t k, vk;
        for (vk = 0u; vk < MOSAIC_POLY; vk++) {
            if (!t->v[vk].active) {
                continue;
            }
            for (k = 0u; k < MOSAIC_VOX_GRAINS; k++) {
                if (mm->v[vk].g[k].active) {
                    act_cnt++;
                }
            }
        }
        for (k = 0u; k < MOSAIC_VIS_GRAINS; k++) {
            if (mv->grains[k].active) {
                mv->grains[k].env *= 0.88f;
                if (mv->grains[k].env < 0.04f) {
                    mv->grains[k].env = 0.0f;
                    mv->grains[k].active = 0u;
                }
            }
        }
        for (k = 0u; k < MOSAIC_ATOMS; k++) {
            mv->atom_x[k] = (uint8_t)(flm_clampf(atoms[k].cent, 0.0f, 1.0f) * 255.0f + 0.5f);
            mv->atom_y[k] = (uint8_t)(flm_clampf(atoms[k].f0_est, 0.0f, 1.0f) * 255.0f + 0.5f);
        }
        mv->atoms_ready = 1u;
        mv->active_grains = (uint8_t)(act_cnt > 255u ? 255u : act_cnt);
        mv->src_id = (uint8_t)src_req;
        mv->lock_mode = (uint8_t)lock_m;
        mv->target_x = vs->cur_x;
        mv->target_y = vs->cur_y;
        mv->atom_len_ms = atom_len_ms;
        mv->dens01 = dens01;
        mv->knn_rad01 = rad01;
        mv->knn_k = (uint8_t)(1u + (uint32_t)(rad01 * 5.0f + 0.5f));
        if (src_lbl) {
            uint32_t si = 0u;
            while (src_lbl[si] && si < sizeof(mv->src_label) - 1u) {
                mv->src_label[si] = src_lbl[si];
                si++;
            }
            mv->src_label[si] = 0;
        }
        mv->active = 1u;
    }
}

static void mosaic_render(track_t *t, voice_t *v, int32_t *out, uint32_t n, const vmod_t *m)
{
    float fl[CTL], fr[CTL];
    int32_t *vside = ul_voice_side_ptr();
    int has_side = 0;
    uint32_t i;

    if (!out || n == 0u || n > CTL) {
        return;
    }

    for (i = 0u; i < n; i++) {
        fl[i] = 0.0f;
        fr[i] = 0.0f;
    }
    mosaic_render_f32(t, v, fl, fr, n, m);

    for (i = 0u; i < n; i++) {
        float mf = 0.5f * (fl[i] + fr[i]);
        float sf = 0.5f * (fr[i] - fl[i]);
        out[i] += (int32_t)(mf >= 0.0f ? (mf * 32768.0f + 0.5f) : (mf * 32768.0f - 0.5f));
        if (sf != 0.0f) {
            vside[i] = (int32_t)(sf >= 0.0f ? (sf * 32768.0f + 0.5f) : (sf * 32768.0f - 0.5f));
            has_side = 1;
        } else {
            vside[i] = 0;
        }
    }
    if (has_side) {
        ul_voice_side_commit();
    }
}

#define MOSAIC_CAT "KLLPBPFKUPBFPKLPBFPUKLLBPFPFFUBP"
_Static_assert(sizeof(MOSAIC_CAT) - 1u == N_MOSAIC_PRESETS, "MOSAIC_CAT == 32 presets");

static const preset_t MOSAIC_PRESETS[N_MOSAIC_PRESETS] = {
    { "VOCAL SHARDS", { MOSAIC_VOCAL,  72,  64,  42,  76,  38, MOSAIC_LOCK_HARD,  64 }, { 12, 88, 110, 62 }, 16, 0, FX(0, 32, 34, 68), PAT(5)  },
    { "AMBIENT SWELL", { MOSAIC_TAPE,   48,  44, 114,  88,  52, MOSAIC_LOCK_HARD,  96 }, { 44, 96, 120, 88 }, 12, 0, FX(0, 44, 38, 82), PAT(5)  },
    { "GLASS RAIN",   { MOSAIC_GLASS,  92,  82,  28,  84,  86, MOSAIC_LOCK_HARD,  88 }, {  0, 86,  92, 74 }, 18, 0, FX(0, 30, 44, 78), PAT(7)  },
    { "NEURAL PLUCK", { MOSAIC_PLUCK,  78,  54,  24,  72,  26, MOSAIC_LOCK_HARD,  42 }, {  0, 76,  42, 46 }, 24, 0, FX(0, 22, 28, 52), PAT(3)  },
    { "BOWED METAL",  { MOSAIC_METAL,  64,  58,  96,  94,  48, MOSAIC_LOCK_HARD,  76 }, { 30, 94, 116, 76 }, 14, 0, FX(2, 36, 36, 74), PAT(5)  },
    { "BRASS CHOPS",  { MOSAIC_BRASS,  84,  52,  36,  74,  22, MOSAIC_LOCK_HARD,  48 }, {  4, 82, 108, 42 }, 24, 0, FX(4, 20, 22, 48), PAT(4)  },
    { "JAZZ BRUSH",   { MOSAIC_TAPE,   74,  68,  34,  92,  64, MOSAIC_LOCK_SOFT,  72 }, {  4, 82,  96, 54 }, 16, 0, FX(0, 28, 32, 64), PAT(12) },
    { "CONCAT CHOIR", { MOSAIC_VOCAL,  56,  62,  86,  90,  46, MOSAIC_LOCK_HARD,  84 }, { 28, 94, 118, 74 }, 14, 0, FX(0, 40, 32, 74), PAT(5)  },

    { "ICE CHIMES",   { MOSAIC_GLASS, 108,  96,  44,  66,  72, MOSAIC_LOCK_SOFT,  92 }, {  0, 90,  78, 76 }, 16, 0, FX(0, 34, 46, 80), PAT(7)  },
    { "HARP MOSAIC",  { MOSAIC_PLUCK,  68,  72,  54,  80,  42, MOSAIC_LOCK_HARD,  68 }, {  0, 86,  68, 62 }, 20, 0, FX(0, 28, 36, 68), PAT(3)  },
    { "HORN SECTION", { MOSAIC_BRASS,  58,  42,  82,  86,  30, MOSAIC_LOCK_HARD,  62 }, { 18, 90, 116, 60 }, 20, 0, FX(2, 26, 24, 58), PAT(4)  },
    { "IRON DRONE",   { MOSAIC_METAL,  34,  24, 118,  96,  62, MOSAIC_LOCK_SOFT,  82 }, { 42, 98, 122, 86 }, 14, 0, FX(6, 36, 38, 78), PAT(5)  },
    { "TAPE MEMORY",  { MOSAIC_TAPE,   42,  52,  92,  82,  34, MOSAIC_LOCK_HARD,  64 }, { 22, 92, 114, 68 }, 14, 0, FX(2, 34, 30, 66), PAT(5)  },
    { "WHISPER MIST", { MOSAIC_VOCAL, 102,  76,  68,  98,  88, MOSAIC_LOCK_SOFT, 104 }, { 32, 94, 114, 82 }, 12, 0, FX(0, 44, 42, 84), PAT(5)  },
    { "MARIMBA PIXEL", { MOSAIC_PLUCK,  52,  76,  22,  64,  18, MOSAIC_LOCK_HARD,  38 }, {  0, 74,  34, 44 }, 22, 0, FX(0, 20, 28, 50), PAT(12) },
    { "CRYSTAL BELL", { MOSAIC_GLASS,  66,  64,  62,  68,   8, MOSAIC_LOCK_HARD,  54 }, {  0, 92,  66, 72 }, 18, 0, FX(0, 28, 38, 72), PAT(7)  },

    { "SYNTH BRASS",  { MOSAIC_BRASS,  96,  68,  48,  84,  28, MOSAIC_LOCK_HARD,  52 }, {  2, 84, 110, 44 }, 26, 0, FX(6, 24, 24, 46), PAT(6)  },
    { "SCRAPED PIPE", { MOSAIC_METAL,  98,  72,  32,  78,  94, MOSAIC_LOCK_FREE,  86 }, {  0, 78,  84, 52 }, 22, 0, FX(6, 24, 38, 62), PAT(13) },
    { "LO-FI VINYL",   { MOSAIC_TAPE,   62,  38,  76,  74,  56, MOSAIC_LOCK_HARD,  58 }, { 16, 88, 112, 62 }, 16, 0, FX(4, 30, 28, 60), PAT(5)  },
    { "FORMANT LEAD", { MOSAIC_VOCAL,  82,  58,  34,  88,  16, MOSAIC_LOCK_HARD,  28 }, {  0, 80, 110, 34 }, 28, 1, FX(4, 18, 26, 42), PAT(1)  },
    { "PIZZICATO STRINGS", { MOSAIC_PLUCK,  64,  48,  18,  68,  20, MOSAIC_LOCK_HARD,  48 }, {  0, 72,  28, 38 }, 22, 0, FX(0, 24, 26, 54), PAT(3)  },
    { "SHARD BASS",   { MOSAIC_BRASS,  38,  18,  40,  78,  14, MOSAIC_LOCK_HARD,  20 }, {  0, 74, 112, 28 }, 30, 1, FX(8, 10, 12, 22), PAT(2)  },
    { "FLUCOMA DRIP",  { MOSAIC_GLASS,  86,  70,  26,  92,  96, MOSAIC_LOCK_SOFT,  98 }, {  4, 86,  86, 68 }, 18, 0, FX(0, 34, 44, 78), PAT(7)  },
    { "WARP CORPUS",  { MOSAIC_METAL,  76,  62,  64, 108,  72, MOSAIC_LOCK_HARD,  88 }, { 14, 90, 114, 66 }, 20, 0, FX(4, 34, 36, 70), PAT(6)  },

    { "ABYSSAL FLUID MAP",  { MOSAIC_ABYSS,  44,  48, 104,  90,  86, MOSAIC_LOCK_SOFT,  98 }, { 34, 96, 118, 86 }, 14, 0, FX(2, 40, 44, 84), PAT(5)  },
    { "CHITIN SWARM 2D",    { MOSAIC_CHITIN, 88,  68,  38, 102,  96, MOSAIC_LOCK_FREE, 106 }, {  6, 86,  96, 64 }, 20, 0, FX(6, 28, 40, 70), PAT(13) },
    { "AUDIOSTELLAR CLOUD", { MOSAIC_ABYSS,  68,  64,  88, 110, 112, MOSAIC_LOCK_SOFT, 118 }, { 30, 94, 116, 88 }, 16, 0, FX(0, 44, 48, 88), PAT(5)  },
    { "REFORMER CREATURE",  { MOSAIC_SC_TRK, 72,  58,  46,  94,  98, MOSAIC_LOCK_SOFT,  92 }, {  4, 84, 106, 56 }, 22, 0, FX(4, 30, 36, 68), PAT(6)  },
    { "ICE FRACTURE WALK",  { MOSAIC_ABYSS, 106,  86,  32,  82,  94, MOSAIC_LOCK_SOFT, 102 }, {  0, 84,  78, 72 }, 20, 0, FX(0, 32, 46, 82), PAT(7)  },
    { "SUBMARINE BUBBLE",   { MOSAIC_ABYSS,  62,  70,  26,  76,  68, MOSAIC_LOCK_HARD,  76 }, {  0, 78,  54, 52 }, 24, 0, FX(0, 26, 38, 66), PAT(12) },
    { "TECTONIC MOSAIC",    { MOSAIC_CHITIN, 28,  20,  96,  84,  42, MOSAIC_LOCK_HARD,  36 }, {  6, 84, 114, 44 }, 28, 1, FX(8, 16, 18, 34), PAT(2)  },
    { "COSMIC:CORPUS VOID", { MOSAIC_CHITIN, 56,  52, 118, 108, 104, MOSAIC_LOCK_SOFT, 116 }, { 48, 98, 122, 96 }, 12, 0, FX(2, 46, 52, 94), PAT(5)  },
};

static const engine_t ENG_MOSAIC = {
    .name       = "MOSAIC",
    .page_title = { "MOSAIC", "CORPUS" },
    .edit = {
        { "CORPUS",   F_ENUM, 0, MOSAIC_V2_SRC_N - 1, 0, N_MOSAIC_V2_SRC, 0 },
        { "CENT X",   F_PCT,  0, 127,                 64, 0,              0 },
        { "PITCH Y",  F_PCT,  0, 127,                 64, 0,              0 },
        { "ATOM LEN", F_PCT,  0, 127,                 56, 0,              0 },
        { "DENSITY",  F_PCT,  0, 127,                 72, 0,              0 },
        { "K-NN RAD", F_PCT,  0, 127,                 36, 0,              0 },
        { "P-LOCK",   F_ENUM, 0, MOSAIC_LOCK_N - 1,   2, N_MOSAIC_LOCK,   0 },
        { "SPREAD",   F_PCT,  0, 127,                 52, 0,              0 },
    },
    .presets  = MOSAIC_PRESETS,
    .npresets = NELEM(MOSAIC_PRESETS),
    .knob     = { P_E1, P_E2, P_E3, P_E4 },
    .poly     = MOSAIC_POLY,
    .mem      = (uint16_t)sizeof(mosaic_mem_t),
    .keep     = 0u,
    .note_on  = mosaic_note_on,
    .render   = mosaic_render,
};

#endif /* UNLEASHED_ENG_MOSAIC_C */
