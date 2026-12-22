/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Felucca Unleashed Contributors
 *
 * Engine #53 SURGE XT v2 (v2.50, Batch 2A - Pure float32 C):
 *   16-voice Dual-Scene Hybrid Synthesizer inspired by Surge XT:
 *     - 12 Oscillator Algorithms:
 *         0 CLAS   : PolyBLEP Saw/Pulse morph + Sub + Unison
 *         1 MODRN  : 2x HIIR PolyBLEP Hard-Sync Saw/Pulse/Tri
 *         2 WTBL   : On-demand streaming .wt/.wav wavetable (ul_wt_cache) w/ harmonic fallback
 *         3 WINDW  : 2x HIIR Hann-windowed formant oscillator
 *         4 SINE   : Phase-feedback & shaped sine oscillator
 *         5 FM2    : 2-Operator Surge FM w/ ADAA2 feedback
 *         6 FM3    : 3-Operator Surge FM w/ 2x HIIR + ADAA2 feedback
 *         7 STRNG  : Karplus-Strong physical string exciter + damping filter
 *         8 TWIST  : Macro FM + ADAA2 wavefolder harmonic synthesizer
 *         9 ALIAS  : Phase/bit-quantized digital Alias oscillator
 *        10 SHNSE  : Pitch-tracked Sample & Hold stepped noise
 *        11 AUDIN  : External Audio-In (ul_voc_ext_buf / ul_voc_file_buf) w/ safe fallback
 *     - Dual Scene Architecture (Single, Dual, KeySplit, ChSplit), 3 Osc/Scene + Noise + Cross-FM/Ring
 *     - Dual ZDF Filters (LP12/24, Ladder, OB-Xd, K35, Diode, HP, BP, Notch, Comb, Warp)
 *       + ADAA2 Waveshaper + 8 Filter Routings (Serial1..3, Dual, Stereo, Ring, Wide, ParW)
 *     - Zero heap usage, zero libm calls, thread-safe under mc_parts (all voice state in .pool). */
#ifndef UNLEASHED_ENG_SURGE_C
#define UNLEASHED_ENG_SURGE_C

#include "../dsp_float.h"
#include "../../fl_simd.h"
#ifndef UNLEASHED_UL_SURGE2_STATE_H
#include "ul_surge2_state.h"
#endif

#if defined(__PI32V2__)
#define SG2_MAX_UNISON 4u
#define SG2_KS_LEN     256u
#define SG2_COMB_LEN   128u
#else
#define SG2_MAX_UNISON 8u
#define SG2_KS_LEN     512u
#define SG2_COMB_LEN   256u
#endif

typedef struct {
    float    ph[SG2_MAX_UNISON];
    float    aux_ph[SG2_MAX_UNISON];
    float    mod2_ph;
    float    fb_z1;
    float    sh_val;
    float    sh_prev;
    uint32_t rng;
    uint8_t  ks_inited;
    uint8_t  rsv[3];
    float    ks_z1;
    float    ks_out_prev;
    float    ks_tick_acc;
    uint32_t ks_pos;
} sg_osc_st_t;

typedef struct {
    sg_osc_st_t osc[3];
    float       ks_buf[SG2_KS_LEN];
    float       comb_buf[SG2_COMB_LEN];
    uint32_t    comb_pos;
    float       f1_s[2][4];
    float       f2_s[2][4];
    float       noise_lp[2];
    float       aeg_lvl;
    uint8_t     aeg_stage;
    float       feg_lvl;
    uint8_t     feg_stage;
    uint8_t     flt_init;
    uint8_t     rsv;
    float       g1_prev;
    float       g2_prev;
    float       drift_ph;
    fm_adaa2_t    adaa_ws[2];
    fm_adaa2_t    adaa_fm[3];
    dsp_hiir_2x_t hiir[2];
} sg_scene_st_t;

typedef struct {
    sg_scene_st_t sc[2];
    uint32_t      ain_pos;
    uint32_t      rng;
    float         sub_ph;
    float         rms_sq;
    float         agc_g;
    float         agc_tgt;
    uint8_t       inited;
    uint8_t       rsv_v[3];
    uint16_t      fade_pos;
    uint16_t      fade_len;
    float         steal_m;
    float         steal_s;
    float         last_m;
    float         last_s;
    float         dc_x1[2];
    float         dc_y1[2];
    dsp_hiir_2x_t hiir[2];
    fm_adaa2_t    adaa_pre[2];
    fm_adaa2_t    adaa_out[2];
} sg_vstate_t;

static sg_vstate_t sg_v[NTRK][NVOICE] __attribute__((section(".pool")));

static const char *const N_SG_MODE[SG2_OSC_N] = {
    "CLAS", "MODRN", "WTBL", "WINDW", "SINE", "FM2",
    "FM3",  "STRNG", "TWIST", "ALIAS", "SHNSE", "AUDIN"
};

static float   sg_g_lut[128];
static float   sg_g3_lut[128];
static uint8_t sg_lut_ready;

static void sg_ensure_luts(void)
{
    uint32_t c;
    if (sg_lut_ready) return;
    for (c = 0u; c < 128u; c++) {
        float hz = 20.0f * fm_exp2f((float)c * (9.80f / 127.0f));
        if (hz > (float)FS * 0.42f) hz = (float)FS * 0.42f;
        float g = fm_tanf(FM_PI * hz / (float)FS);
        sg_g_lut[c] = g;
        sg_g3_lut[c] = g / (1.0f + g);
    }
    sg_lut_ready = 1u;
}

static inline uint32_t sg2_xorshift(uint32_t *s)
{
    uint32_t x = *s ? *s : 0x6D2B79F5u;
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    *s = x ? x : 1u;
    return x;
}

static inline float sg2_randf(uint32_t *s)
{
    return (float)(int32_t)(sg2_xorshift(s) >> 8) * (1.0f / 8388608.0f) - 1.0f;
}

static inline float sg2_wrap01(float p)
{
    p -= fm_floorf(p);
    return (p < 0.0f) ? (p + 1.0f) : p;
}

static inline float sg2_polyblep(float p, float dt)
{
    if (dt <= 0.0f || dt >= 0.5f) return 0.0f;
    if (p < dt) {
        float t = p / dt;
        return t + t - t * t - 1.0f;
    }
    if (p > 1.0f - dt) {
        float t = (p - 1.0f) / dt;
        return t * t + t + t + 1.0f;
    }
    return 0.0f;
}

static inline float sg2_saw(float p, float dt)
{
    return (2.0f * p - 1.0f) - sg2_polyblep(p, dt);
}

static inline float sg2_pulse(float p, float dt, float pw)
{
    float s = (p < pw) ? 1.0f : -1.0f;
    s += sg2_polyblep(p, dt);
    s -= sg2_polyblep(sg2_wrap01(p - pw), dt);
    return s;
}

static inline float sg2_nyq_taper(float dph, float harm)
{
    float hi = dph * harm;
    if (hi <= 0.38f) return 1.0f;
    if (hi >= 0.46f) return 0.0f;
    return (0.46f - hi) * (1.0f / 0.08f);
}

static inline float sg2_cutoff_g(float cut_0127)
{
    float c = fm_clampf(cut_0127, 0.0f, 127.0f);
    uint32_t i0 = (uint32_t)c;
    if (i0 >= 127u) return sg_g_lut[127];
    float fr = c - (float)i0;
    return sg_g_lut[i0] + (sg_g_lut[i0 + 1u] - sg_g_lut[i0]) * fr;
}

/* Cache a DWAVE 19x64 harmonic wavetable object into ul_wt_cache[] on demand (runs in block/note_on) */
static int sg2_cache_from_dwv_obj(const dwv_wt_obj_t *obj, uint32_t hash, const char *name)
{
    uint32_t i, f, n, k;
    int victim = -1;
    if (!obj) return -1;
    int ex = ul_wt_cache_find(hash, name);
    if (ex >= 0) return ex;

    for (i = 0u; i < UL_WT_CACHE_SLOTS; i++) {
        if (!ul_wt_cache[i].valid) { victim = (int)i; break; }
    }
    if (victim < 0) {
        uint32_t best_tick = 0xFFFFFFFFu;
        victim = 0;
        for (i = 0u; i < UL_WT_CACHE_SLOTS; i++) {
            if (ul_wt_cache[i].lru_tick <= best_tick) {
                best_tick = ul_wt_cache[i].lru_tick;
                victim = (int)i;
            }
        }
    }

    ul_wt_lru_t *dst = &ul_wt_cache[victim];
    uint32_t nf = obj->nf;
    if (nf == 0u || nf > UL_WT_MAX_FRAMES) nf = DWV_F;
    dst->nf = nf;
    for (f = 0u; f < nf; f++) {
        uint32_t sf = (f < DWV_F) ? f : (DWV_F - 1u);
        for (n = 0u; n < UL_WT_FRAME_PTS; n++) {
            float acc = 0.0f;
            float base = (float)n * (1.0f / (float)UL_WT_FRAME_PTS);
            for (k = 1u; k <= DWV_H; k++) {
                uint8_t enc = obj->amp[sf * DWV_H + k - 1u];
                if (!enc) continue;
                float a = (float)dwv_wt_q16(enc) * (1.0f / 65536.0f);
                acc += a * fm_sin_turns((float)k * base);
            }
            dst->table[f][n] = acc;
        }
    }
    ul_wt_normalize_table(dst);
    dst->hash = hash ? hash : ul_wt_name_hash(name);
    ul_wt_copy_name(dst->name, (name && name[0]) ? name : obj->name);
    dst->valid = 1u;
    dst->lru_tick = ++ul_wt_lru_clock;
    return victim;
}

static void sg2_resolve_wt_bindings(uint32_t ti)
{
    uint32_t s, o;
    if (ti >= NTRK) return;
    for (s = 0u; s < 2u; s++) {
        for (o = 0u; o < 3u; o++) {
            ul_sx2_wt_bind_t *wb = &ul_sx2_wt_bind[ti][s][o];
            if (wb->wt_hash == 0u && wb->wt_name[0] == '\0') {
                wb->cache_slot = -1;
                continue;
            }
            if (wb->cache_slot >= 0 && (uint32_t)wb->cache_slot < UL_WT_CACHE_SLOTS &&
                ul_wt_cache[wb->cache_slot].valid &&
                ((wb->wt_hash != 0u && ul_wt_cache[wb->cache_slot].hash == wb->wt_hash) ||
                 ul_wt_name_eq_ci(ul_wt_cache[wb->cache_slot].name, wb->wt_name))) {
                continue;
            }
            int slot = ul_wt_cache_find(wb->wt_hash, wb->wt_name);
            if (slot < 0) {
                uint32_t x;
                for (x = 0u; x < dwv_xcount; x++) {
                    if ((wb->wt_hash != 0u && dwv_xhash[x] == wb->wt_hash) ||
                        (wb->wt_name[0] && ul_wt_name_eq_ci(dwv_xtab[x].name, wb->wt_name))) {
                        slot = sg2_cache_from_dwv_obj(&dwv_xtab[x], dwv_xhash[x],
                                                      wb->wt_name[0] ? wb->wt_name : dwv_xtab[x].name);
                        break;
                    }
                }
            }
            wb->cache_slot = (int16_t)slot;
        }
    }
}

static inline void sg2_ensure_base(const track_t *t)
{
    uint32_t ti = (uint32_t)(t - trk) % NTRK;
    if (ul_sx2_active[ti] && !ul_sx2_base_init[ti]) {
        int32_t e4 = t->p[P_E4];
        int32_t e1 = t->p[P_E1];
        ul_sx2_base_e4[ti] = (uint8_t)(e4 < 0 ? 0 : (e4 > 127 ? 127 : e4));
        ul_sx2_base_e1[ti] = (uint8_t)(e1 < 0 ? 0 : (e1 > 127 ? 127 : e1));
        ul_sx2_base_init[ti] = 1u;
    }
}

static void sg2_block(track_t *t)
{
    uint32_t ti = (uint32_t)(t - trk) % NTRK;
    sg_ensure_luts();
    sg2_ensure_base(t);
    if (ul_sx2_active[ti])
        sg2_resolve_wt_bindings(ti);
}

static void sg_init_osc_state(sg_osc_st_t *os, float base_ph, uint32_t seed)
{
    uint32_t k;
    memset(os, 0, sizeof *os);
    for (k = 0u; k < SG2_MAX_UNISON; k++) {
        float ph_off = (k == 0u) ? 0.0f : (((k & 1u) ? 1.0f : -1.0f) * (float)((k + 1u) >> 1) * 0.23606798f);
        os->ph[k] = sg2_wrap01(base_ph + ph_off);
        os->aux_ph[k] = os->ph[k];
    }
    os->mod2_ph = sg2_wrap01(base_ph + 0.25f);
    os->rng = seed ? seed : 0x12345678u;
    os->sh_val = sg2_randf(&os->rng) * 0.7f;
    os->sh_prev = os->sh_val;
}

static inline float sg2_soft_limit(float x)
{
    float ax = fm_fabsf(x);
    if (ax <= 0.75f) return x;
    float over = ax - 0.75f;
    float lim = 0.75f + 0.45f * fm_tanhf(over * (1.0f / 0.45f));
    return (x >= 0.0f) ? lim : -lim;
}

static void sg_note_on(track_t *t, voice_t *v)
{
    uint32_t ti = (uint32_t)(t - trk) % NTRK;
    uint32_t vi = (uint32_t)(v - t->v) % NVOICE;
    sg_vstate_t *vs = &sg_v[ti][vi];
    float base_ph = (float)v->ph[0] * (1.0f / 4294967296.0f);
    uint32_t seed = (v->age * 2654435761u) ^ ((uint32_t)v->note * 1597334677u) ^ (ti << 8) ^ vi;
    uint32_t s, o;
    int was_active;

    sg_ensure_luts();
    sg2_ensure_base(t);
    if (ul_sx2_active[ti])
        sg2_resolve_wt_bindings(ti);

    was_active = (vs->inited != 0u) &&
                 (fm_fabsf(vs->last_m) > 1e-4f || fm_fabsf(vs->last_s) > 1e-4f ||
                  vs->sc[0].aeg_lvl > 1e-4f || vs->sc[1].aeg_lvl > 1e-4f);

    if (!was_active) {
        memset(vs, 0, sizeof *vs);
        vs->inited = 1u;
        vs->rms_sq = 0.04f;
        vs->agc_g = 1.15f;
        vs->agc_tgt = 1.15f;
        dsp_hiir_2x_init(&vs->hiir[0]);
        dsp_hiir_2x_init(&vs->hiir[1]);
        dsp_hiir_2x_init(&vs->sc[0].hiir[0]);
        dsp_hiir_2x_init(&vs->sc[0].hiir[1]);
        dsp_hiir_2x_init(&vs->sc[1].hiir[0]);
        dsp_hiir_2x_init(&vs->sc[1].hiir[1]);
        fm_adaa2_init(&vs->adaa_pre[0]);
        fm_adaa2_init(&vs->adaa_pre[1]);
        fm_adaa2_init(&vs->adaa_out[0]);
        fm_adaa2_init(&vs->adaa_out[1]);
        if (t->p[P_ATK] <= 6 || (ul_sx2_active[ti] && ul_sx2_cfg[ti].scene[0].aeg[0] <= 6u)) {
            vs->fade_pos = 0u;
            vs->fade_len = (uint16_t)((FS * 15u + 5000u) / 10000u);
        }
    } else {
        /* Smooth ~3 ms anti-click micro-fade on stolen/retriggered voices without hard-zeroing audio history */
        vs->steal_m = (v->env_out > 0) ? vs->last_m : 0.0f;
        vs->steal_s = (v->env_out > 0) ? vs->last_s : 0.0f;
        vs->fade_pos = 0u;
        vs->fade_len = (uint16_t)((FS * 3u + 500u) / 1000u);
        vs->agc_g = fm_clampf(vs->agc_g, 0.75f, 2.0f);
        vs->agc_tgt = vs->agc_g;
    }

    vs->rng = seed ? seed : 0x9E3779B9u;
    vs->sub_ph = sg2_wrap01(base_ph * 0.5f);
    for (s = 0u; s < 2u; s++) {
        sg_scene_st_t *sc = &vs->sc[s];
        for (o = 0u; o < 3u; o++) {
            sg_init_osc_state(&sc->osc[o], base_ph, seed ^ (s * 0x517cc1b7u + o * 0x85ebca6bu));
            fm_adaa2_init(&sc->adaa_fm[o]);
        }
        memset(sc->f1_s, 0, sizeof sc->f1_s);
        memset(sc->f2_s, 0, sizeof sc->f2_s);
        sc->noise_lp[0] = sc->noise_lp[1] = 0.0f;
        sc->comb_pos = 0u;
        sc->aeg_stage = 1u;
        sc->aeg_lvl = 0.0f;
        sc->feg_stage = 1u;
        sc->feg_lvl = 0.0f;
        sc->flt_init = 0u;
        sc->g1_prev = 0.0f;
        sc->g2_prev = 0.0f;
        sc->drift_ph = sg2_wrap01(base_ph + (float)s * 0.37f);
        fm_adaa2_init(&sc->adaa_ws[0]);
        fm_adaa2_init(&sc->adaa_ws[1]);
    }
}

/* Single-sample Surge XT oscillator kernel supporting all 12 modes */
static inline void sg2_osc_step(
    uint32_t ti, uint32_t sc_idx, uint32_t osc_idx,
    sg_scene_st_t *sc_st, sg_osc_st_t *os, dsp_hiir_2x_t *hiir,
    uint8_t type, float dph, uint32_t n_un, float det_norm,
    float shape01, float p1_n, float p2_n, float p3_n,
    float fm_in, int stereo_un, int is_audio_ctx, uint32_t ain_idx,
    float *out_m, float *out_s)
{
    static const float DET_MUL[SG2_MAX_UNISON] = {
        0.0f, -1.0f, 1.0f, -0.5f, 0.5f
#if SG2_MAX_UNISON > 5u
        , -0.75f, 0.75f, -0.25f
#endif
    };
    static const float UNI_PAN[SG2_MAX_UNISON] = {
        0.0f, -0.78f, 0.78f, -0.45f, 0.45f
#if SG2_MAX_UNISON > 5u
        , -0.92f, 0.92f, -0.22f
#endif
    };

    float udph[SG2_MAX_UNISON];
    uint32_t k;
    if (n_un < 1u) n_un = 1u;
    if (n_un > SG2_MAX_UNISON) n_un = SG2_MAX_UNISON;
    float inv_un = (n_un > 1u) ? fm_rsqrtf((float)n_un) : 1.0f;

    /* v5.28: 4-lane SIMD unison phase-increment calculation */
    if (n_un >= 4u) {
        fl_f32x4_t v_dph = fl_vsplat4(dph);
        fl_f32x4_t v_k   = fl_vsplat4(det_norm * 0.022f);
        fl_f32x4_t v_lo  = fl_vsplat4(1e-6f);
        fl_f32x4_t v_hi  = fl_vsplat4(0.48f);
        for (k = 0u; k + 4u <= n_un; k += 4u) {
            fl_f32x4_t v_mul = fl_vfma4(fl_vloadu4(&DET_MUL[k]), v_k, fl_vsplat4(1.0f));
            fl_vstoreu4(&udph[k], fl_vclamp4(fl_vmul4(v_dph, v_mul), v_lo, v_hi));
        }
    } else {
        k = 0u;
    }
    for (; k < n_un; k++) {
        float d = dph * (1.0f + DET_MUL[k] * det_norm * 0.022f);
        if (d < 1e-6f) d = 1e-6f;
        if (d > 0.48f) d = 0.48f;
        udph[k] = d;
    }

    float acc_m = 0.0f, acc_s = 0.0f;

    switch (type) {
    default:
    case SG2_CLAS: {
        float pw = fm_clampf(0.08f + 0.84f * (0.5f + 0.35f * p1_n + 0.5f * (shape01 - 0.5f)), 0.08f, 0.92f);
        for (k = 0u; k < n_un; k++) {
            float p = sg2_wrap01(os->ph[k] + fm_in);
            float dt = udph[k];
            float sw = sg2_saw(p, dt);
            float sq = sg2_pulse(sg2_wrap01(p + 0.0625f), dt, pw);
            float sk = sw + (sq - sw) * shape01;
            acc_m += sk;
            if (stereo_un) acc_s += sk * UNI_PAN[k];
            os->ph[k] = sg2_wrap01(os->ph[k] + dt);
        }
        acc_m *= inv_un;
        if (stereo_un) acc_s *= inv_un;
        break;
    }

    case SG2_MODRN: {
        float sync_ratio = 1.0f + 3.2f * shape01 + fm_maxf(p1_n, 0.0f) * 2.0f;
        float os_m[2] = {0.0f, 0.0f}, os_s[2] = {0.0f, 0.0f};
        uint32_t os_i;
        for (os_i = 0u; os_i < 2u; os_i++) {
            float sm = 0.0f, ss = 0.0f;
            for (k = 0u; k < n_un; k++) {
                float dth = udph[k] * 0.5f;
                float sdth = fm_minf(dth * sync_ratio, 0.45f);
                float prev = os->ph[k];
                float next = prev + dth;
                if (next >= 1.0f) {
                    next -= 1.0f;
                    os->aux_ph[k] = sg2_wrap01(next * sync_ratio);
                }
                os->ph[k] = next;
                float sp = sg2_wrap01(os->aux_ph[k] + fm_in);
                float s_sync = sg2_saw(sp, sdth);
                float s_base = sg2_saw(sg2_wrap01(next + fm_in), dth);
                float sk = 0.72f * s_sync + 0.28f * s_base;
                sm += sk;
                if (stereo_un) ss += sk * UNI_PAN[k];
                os->aux_ph[k] = sg2_wrap01(os->aux_ph[k] + sdth);
            }
            os_m[os_i] = sm * inv_un;
            os_s[os_i] = ss * inv_un;
        }
        /* v5.28: Wire allocated HIIR 2x polyphase halfband decimator for SG2_MODRN hard-sync */
        if (hiir) {
            acc_m = dsp_hiir_2x_down(hiir, os_m[0], os_m[1]);
        } else {
            acc_m = 0.5f * (os_m[0] + os_m[1]);
        }
        if (stereo_un) acc_s = 0.5f * (os_s[0] + os_s[1]);
        break;
    }

    case SG2_WTBL: {
        int wt_slot = (ti < NTRK && sc_idx < 2u && osc_idx < 3u)
                    ? (int)ul_sx2_wt_bind[ti][sc_idx][osc_idx].cache_slot : -1;
        if (wt_slot >= 0 && (uint32_t)wt_slot < UL_WT_CACHE_SLOTS && ul_wt_cache[wt_slot].valid) {
            for (k = 0u; k < n_un; k++) {
                float p = sg2_wrap01(os->ph[k] + fm_in);
                float dt = udph[k];
                float sk = ul_wt_sample(wt_slot, shape01, p, dt);
                acc_m += sk;
                if (stereo_un) acc_s += sk * UNI_PAN[k];
                os->ph[k] = sg2_wrap01(os->ph[k] + dt);
            }
        } else {
            /* Built-in 4-frame band-limited harmonic wavetable morph */
            float seg_f = shape01 * 3.0f;
            uint32_t seg = (seg_f < 1.0f) ? 0u : ((seg_f < 2.0f) ? 1u : 2u);
            float fr = seg_f - (float)seg;
            for (k = 0u; k < n_un; k++) {
                float p = sg2_wrap01(os->ph[k] + fm_in);
                float dt = udph[k];
                float s;
                if (seg == 0u) {
                    float f0 = 0.75f * fm_sin_turns(p) + 0.25f * sg2_nyq_taper(dt, 2.0f) * fm_sin_turns(p * 2.0f);
                    float f1 = 0.50f * fm_sin_turns(p)
                             + 0.28f * sg2_nyq_taper(dt, 3.0f) * fm_sin_turns(p * 3.0f)
                             + 0.22f * sg2_nyq_taper(dt, 5.0f) * fm_sin_turns(p * 5.0f);
                    s = f0 + (f1 - f0) * fr;
                } else if (seg == 1u) {
                    float f1 = 0.50f * fm_sin_turns(p)
                             + 0.28f * sg2_nyq_taper(dt, 3.0f) * fm_sin_turns(p * 3.0f)
                             + 0.22f * sg2_nyq_taper(dt, 5.0f) * fm_sin_turns(p * 5.0f);
                    float f2 = sg2_saw(p, dt);
                    s = f1 + (f2 - f1) * fr;
                } else {
                    float f2 = sg2_saw(p, dt);
                    float f3 = 0.42f * fm_sin_turns(p)
                             + 0.32f * sg2_nyq_taper(dt, 4.0f) * fm_sin_turns(p * 4.0f)
                             + 0.26f * sg2_nyq_taper(dt, 7.0f) * fm_sin_turns(p * 7.0f);
                    s = f2 + (f3 - f2) * fr;
                }
                acc_m += s;
                if (stereo_un) acc_s += s * UNI_PAN[k];
                os->ph[k] = sg2_wrap01(os->ph[k] + dt);
            }
        }
        acc_m *= inv_un;
        if (stereo_un) acc_s *= inv_un;
        break;
    }

    case SG2_WINDW: {
        float form_ratio = 1.0f + 7.0f * shape01 + p1_n * 2.0f;
        if (form_ratio < 0.5f) form_ratio = 0.5f;
        for (k = 0u; k < n_un; k++) {
            float dt = udph[k];
            float fdt = fm_minf(dt * form_ratio, 0.46f);
            float prev = os->ph[k];
            float next = prev + dt;
            if (next >= 1.0f) {
                next -= 1.0f;
                os->aux_ph[k] = sg2_wrap01(next * form_ratio);
            }
            os->ph[k] = next;
            float win = 0.5f * (1.0f - fm_sin_turns(sg2_wrap01(next + 0.25f)));
            float car = fm_sin_turns(sg2_wrap01(os->aux_ph[k] + fm_in));
            float sk = car * win * 1.414f;
            acc_m += sk;
            if (stereo_un) acc_s += sk * UNI_PAN[k];
            os->aux_ph[k] = sg2_wrap01(os->aux_ph[k] + fdt);
        }
        acc_m *= inv_un;
        if (stereo_un) acc_s *= inv_un;
        break;
    }

    case SG2_SINE: {
        float fb_amt = 0.38f * shape01 + 0.20f * fm_maxf(p1_n, 0.0f);
        float sh_mix = fm_clampf(p2_n * 0.5f + 0.5f, 0.0f, 1.0f);
        for (k = 0u; k < n_un; k++) {
            float p = sg2_wrap01(os->ph[k] + fm_in + os->fb_z1 * fb_amt);
            float s = fm_sin_turns(p);
            if (p2_n > 0.1f) {
                float s2 = fm_sin_turns(sg2_wrap01(p * 2.0f)) * 0.5f;
                s = s * (1.0f - 0.35f * sh_mix) + s2 * (0.35f * sh_mix);
            }
            os->fb_z1 = 0.5f * (os->fb_z1 + s);
            acc_m += s;
            if (stereo_un) acc_s += s * UNI_PAN[k];
            os->ph[k] = sg2_wrap01(os->ph[k] + udph[k]);
        }
        acc_m *= inv_un;
        if (stereo_un) acc_s *= inv_un;
        break;
    }

    case SG2_FM2: {
        static const float FM2_RATIOS[8] = { 0.5f, 1.0f, 1.5f, 2.0f, 3.0f, 4.0f, 5.0f, 7.0f };
        uint32_t ridx = (uint32_t)fm_clampf((p1_n * 0.5f + 0.5f) * 7.99f, 0.0f, 7.0f);
        float ratio = FM2_RATIOS[ridx];
        float idx = 1.65f * shape01;
        float fb = 0.30f * fm_clampf(p2_n * 0.5f + 0.5f, 0.0f, 1.0f);
        float m1 = fm_sin_turns(sg2_wrap01(os->aux_ph[0] + os->fb_z1 * fb));
        float fb_t = fm_tanh_adaa2(m1, &sc_st->adaa_fm[osc_idx]);
        os->fb_z1 = 0.5f * (os->fb_z1 + fb_t);
        acc_m = fm_sin_turns(sg2_wrap01(os->ph[0] + fm_in + m1 * idx));
        os->ph[0] = sg2_wrap01(os->ph[0] + udph[0]);
        os->aux_ph[0] = sg2_wrap01(os->aux_ph[0] + fm_minf(udph[0] * ratio, 0.48f));
        break;
    }

    case SG2_FM3: {
        float r1 = 2.0f + fm_clampf(p1_n, -1.0f, 1.0f);
        float r2 = 1.5f + fm_clampf(p2_n, -1.0f, 1.0f);
        float fb_amt = 0.28f * fm_clampf(p3_n * 0.5f + 0.5f, 0.0f, 1.0f);
        float fm_idx = 1.45f * shape01;
        float dt0 = udph[0] * 0.5f;
        float dt1 = fm_minf(dt0 * r1, 0.46f);
        float dt2 = fm_minf(dt0 * r2, 0.46f);
        float os0, os1;
        {
            float fb_lim = fm_tanh_adaa2(os->fb_z1, &sc_st->adaa_fm[osc_idx]);
            float m1 = fm_sin_turns(sg2_wrap01(os->aux_ph[0] + fb_lim * fb_amt));
            float m2 = fm_sin_turns(os->mod2_ph);
            os->fb_z1 = 0.5f * (os->fb_z1 + m1);
            os0 = fm_sin_turns(sg2_wrap01(os->ph[0] + fm_in + (m1 + 0.5f * m2) * fm_idx));
            os->ph[0] = sg2_wrap01(os->ph[0] + dt0);
            os->aux_ph[0] = sg2_wrap01(os->aux_ph[0] + dt1);
            os->mod2_ph = sg2_wrap01(os->mod2_ph + dt2);
        }
        {
            float fb_lim = fm_tanh_adaa2(os->fb_z1, &sc_st->adaa_fm[osc_idx]);
            float m1 = fm_sin_turns(sg2_wrap01(os->aux_ph[0] + fb_lim * fb_amt));
            float m2 = fm_sin_turns(os->mod2_ph);
            os->fb_z1 = 0.5f * (os->fb_z1 + m1);
            os1 = fm_sin_turns(sg2_wrap01(os->ph[0] + fm_in + (m1 + 0.5f * m2) * fm_idx));
            os->ph[0] = sg2_wrap01(os->ph[0] + dt0);
            os->aux_ph[0] = sg2_wrap01(os->aux_ph[0] + dt1);
            os->mod2_ph = sg2_wrap01(os->mod2_ph + dt2);
        }
        if (hiir) {
            acc_m = dsp_hiir_2x_down(hiir, os0, os1);
        } else {
            acc_m = 0.5f * (os0 + os1);
        }
        break;
    }

    case SG2_STRING: {
        float period = 1.0f / (dph > 1e-5f ? dph : 1e-5f);
        uint32_t stride = 1u;
        while (period / (float)stride > (float)(SG2_KS_LEN - 4u) && stride < 8u)
            stride <<= 1;
        float eff_len = fm_clampf(period / (float)stride, 3.0f, (float)(SG2_KS_LEN - 3u));
        uint32_t mask = SG2_KS_LEN - 1u;

        if (!os->ks_inited) {
            uint32_t j;
            uint32_t fill_n = (uint32_t)eff_len + 2u;
            if (fill_n > SG2_KS_LEN) fill_n = SG2_KS_LEN;
            float pick_pos = fm_clampf(0.12f + 0.38f * shape01, 0.05f, 0.5f);
            float lp = 0.0f;
            float brt = 0.25f + 0.70f * shape01;
            for (j = 0u; j < SG2_KS_LEN; j++)
                sc_st->comb_buf[j < SG2_COMB_LEN ? j : 0u] = sc_st->comb_buf[j < SG2_COMB_LEN ? j : 0u]; /* untouched */
            for (j = 0u; j < fill_n; j++) {
                float r = sg2_randf(&os->rng);
                lp += brt * (r - lp);
                sc_st->ks_buf[j] = lp;
            }
            /* Comb-filter pluck position */
            uint32_t pick_d = (uint32_t)(eff_len * pick_pos);
            if (pick_d >= 1u && pick_d < fill_n) {
                for (j = fill_n - 1u; j >= pick_d; j--)
                    sc_st->ks_buf[j] -= 0.65f * sc_st->ks_buf[j - pick_d];
            }
            os->ks_pos = 0u;
            os->ks_z1 = 0.0f;
            os->ks_out_prev = sc_st->ks_buf[0];
            os->ks_tick_acc = 0.0f;
            os->ks_inited = 1u;
        }

        os->ks_tick_acc += 1.0f / (float)stride;
        if (os->ks_tick_acc >= 1.0f) {
            os->ks_tick_acc -= 1.0f;
            float rd = (float)os->ks_pos - eff_len;
            while (rd < 0.0f) rd += (float)SG2_KS_LEN;
            uint32_t r0 = ((uint32_t)rd) & mask;
            uint32_t r1 = (r0 + 1u) & mask;
            float frac = rd - (float)((uint32_t)rd);
            float tap = sc_st->ks_buf[r0] + (sc_st->ks_buf[r1] - sc_st->ks_buf[r0]) * frac;
            float damp = fm_clampf(0.18f + 0.62f * shape01 + 0.20f * p1_n, 0.08f, 0.92f);
            float fbk = fm_clampf(0.992f + 0.006f * p2_n, 0.960f, 0.9985f);
            os->ks_z1 = os->ks_z1 + damp * (tap - os->ks_z1);
            float wr = fm_clampf(os->ks_z1 * fbk, -1.5f, 1.5f);
            os->ks_out_prev = sc_st->ks_buf[os->ks_pos & mask];
            sc_st->ks_buf[os->ks_pos & mask] = wr;
            os->ks_pos = (os->ks_pos + 1u) & mask;
        }
        float cur = sc_st->ks_buf[(os->ks_pos - 1u) & mask];
        acc_m = os->ks_out_prev + (cur - os->ks_out_prev) * os->ks_tick_acc;
        acc_m = fm_clampf(acc_m, -1.2f, 1.2f);
        break;
    }

    case SG2_TWIST: {
        float ratio = 1.0f + 3.0f * fm_clampf(p1_n * 0.5f + 0.5f, 0.0f, 1.0f);
        float fm_idx = 0.95f * shape01;
        float fold_drv = 1.0f + 2.8f * shape01 + 1.2f * fm_maxf(p2_n, 0.0f);
        float mod = fm_sin_turns(os->aux_ph[0]);
        float car = fm_sin_turns(sg2_wrap01(os->ph[0] + fm_in + mod * fm_idx));
        acc_m = fm_fold_adaa2(car * fold_drv, &sc_st->adaa_fm[osc_idx]);
        os->ph[0] = sg2_wrap01(os->ph[0] + udph[0]);
        os->aux_ph[0] = sg2_wrap01(os->aux_ph[0] + fm_minf(udph[0] * ratio, 0.48f));
        break;
    }

    case SG2_ALIAS: {
        uint32_t qbits = 2u + (uint32_t)(shape01 * 5.0f); /* 2..7 bits of phase quant */
        float qsteps = (float)(1u << (8u - qbits));
        if (qsteps < 4.0f) qsteps = 4.0f;
        for (k = 0u; k < n_un; k++) {
            float p = sg2_wrap01(os->ph[k] + fm_in);
            float qp = fm_floorf(p * qsteps) / qsteps;
            float v1 = fm_sin_turns(qp);
            float v2 = 2.0f * qp - 1.0f;
            float sk = 0.55f * (v1 - v2);
            acc_m += sk;
            if (stereo_un) acc_s += sk * UNI_PAN[k];
            os->ph[k] = sg2_wrap01(os->ph[k] + udph[k]);
        }
        acc_m *= inv_un;
        if (stereo_un) acc_s *= inv_un;
        break;
    }

    case SG2_SHNOISE: {
        float mult = 0.25f + 7.75f * shape01;
        float slew = fm_clampf(0.5f + 0.5f * p1_n, 0.02f, 1.0f);
        for (k = 0u; k < n_un; k++) {
            float dt = fm_minf(udph[k] * mult, 0.48f);
            float next = os->ph[k] + dt;
            if (next >= 1.0f) {
                next -= 1.0f;
                os->sh_val = sg2_randf(&os->rng) * 0.85f;
            }
            os->ph[k] = next;
            os->sh_prev += slew * (os->sh_val - os->sh_prev);
            acc_m += os->sh_prev;
            if (stereo_un) acc_s += os->sh_prev * UNI_PAN[k];
        }
        acc_m *= inv_un;
        if (stereo_un) acc_s *= inv_un;
        break;
    }

    case SG2_AUDIOIN: {
        float s = 0.0f;
        if (is_audio_ctx && ul_voc_ext_active_frames > 0u) {
            s = (float)ul_voc_ext_buf[ain_idx % CTL] * (1.0f / 32768.0f);
        } else if (ul_voc_file.loaded && ul_voc_file.len > 0u) {
            uint32_t pos = os->ks_pos % ul_voc_file.len;
            s = (float)ul_voc_file_buf[pos] * (1.0f / 32768.0f);
            os->ks_pos = (pos + 1u) % ul_voc_file.len;
        } else {
            /* Safe warm analog hum + soft filtered noise fallback */
            float n = sg2_randf(&os->rng) * 0.08f;
            float h = fm_sin_turns(os->ph[0]) * 0.24f;
            os->ph[0] = sg2_wrap01(os->ph[0] + udph[0]);
            s = h + n;
        }
        acc_m = fm_clampf(s, -1.0f, 1.0f);
        break;
    }
    }

    *out_m = acc_m;
    *out_s = acc_s;
}

/* Single-channel Dual-Topology ZDF Filter Evaluator (LP12/24, Ladder, OB-Xd, K35, Diode, HP, BP, Notch, Comb, Warp) */
static inline float sg2_filter_run(
    uint8_t ftype, float x, float g, float k_res,
    float *s, float *comb_buf, uint32_t *comb_pos, int advance_comb)
{
    if (!(x >= -16.0f && x <= 16.0f)) x = 0.0f;
    float a1 = 1.0f / (1.0f + g * (g + k_res));
    float a2 = g * a1;
    float a3 = g * a2;

    switch (ftype) {
    default:
    case SG2_FLT_LP12: {
        float v3 = x - s[1];
        float v1 = a1 * s[0] + a2 * v3;
        float v2 = s[1] + a2 * s[0] + a3 * v3;
        s[0] = fm_flush(2.0f * v1 - s[0]);
        s[1] = fm_flush(2.0f * v2 - s[1]);
        return v2;
    }
    case SG2_FLT_LP24: {
        float v3 = x - s[1];
        float v1 = a1 * s[0] + a2 * v3;
        float v2 = s[1] + a2 * s[0] + a3 * v3;
        s[0] = fm_flush(2.0f * v1 - s[0]);
        s[1] = fm_flush(2.0f * v2 - s[1]);
        float w3 = v2 - s[3];
        float w1 = a1 * s[2] + a2 * w3;
        float w2 = s[3] + a2 * s[2] + a3 * w3;
        s[2] = fm_flush(2.0f * w1 - s[2]);
        s[3] = fm_flush(2.0f * w2 - s[3]);
        return w2;
    }
    case SG2_FLT_LADDER: {
        /* ZDF/TPT 4-pole ladder solving zero-delay feedback loop gain S & G^4 */
        float res = (2.0f - k_res) * 1.98f;
        float G = g / (1.0f + g);
        float G2 = G * G;
        float G3 = G2 * G;
        float G4 = G2 * G2;
        float S = G3 * s[0] + G2 * s[1] + G * s[2] + s[3];
        float u = fm_tanhf((x - res * S) / (1.0f + res * G4));
        float y0 = s[0] + G * (u - s[0]);
        float y1 = s[1] + G * (y0 - s[1]);
        float y2 = s[2] + G * (y1 - s[2]);
        float y3 = s[3] + G * (y2 - s[3]);
        s[0] = fm_flush(2.0f * y0 - s[0]);
        s[1] = fm_flush(2.0f * y1 - s[1]);
        s[2] = fm_flush(2.0f * y2 - s[2]);
        s[3] = fm_flush(2.0f * y3 - s[3]);
        return y3 * (1.0f + 0.22f * res);
    }
    case SG2_FLT_OBXD: {
        float v3 = x - s[1] - 0.15f * fm_tanhf(s[0]);
        float v1 = a1 * s[0] + a2 * v3;
        float v2 = s[1] + a2 * s[0] + a3 * v3;
        s[0] = fm_flush(2.0f * v1 - s[0]);
        s[1] = fm_flush(2.0f * v2 - s[1]);
        float hp = x - k_res * v1 - v2;
        return 0.78f * v2 + 0.22f * v1 - 0.08f * hp;
    }
    case SG2_FLT_K35: {
        /* ZDF/TPT Korg MS-20 K35 2-pole LPF solving zero-delay feedback loop */
        float res = (2.0f - k_res) * 0.98f;
        float G = g / (1.0f + g);
        float S35 = G * (s[0] - s[1]) + s[1];
        float u = (x - res * S35) / (1.0f + res * G * G);
        float y1 = fm_tanhf(u * 1.2f);
        float lp1 = s[0] + G * (y1 - s[0]);
        float lp2 = s[1] + G * (lp1 - s[1]);
        s[0] = fm_flush(2.0f * lp1 - s[0]);
        s[1] = fm_flush(2.0f * lp2 - s[1]);
        return lp2 * 1.15f;
    }
    case SG2_FLT_DIODE: {
        /* ZDF/TPT 4-pole diode ladder with exact zero-delay loop solve */
        float res = (2.0f - k_res) * 1.80f;
        float G = g / (1.0f + g);
        float G2 = G * G;
        float G3 = G2 * G;
        float G4 = G2 * G2;
        float S = G3 * s[0] + G2 * s[1] + G * s[2] + s[3];
        float u = fm_tanhf(((x - res * S) / (1.0f + res * G4)) * 1.1f);
        float y0 = s[0] + G * (u - s[0]);
        float y1 = s[1] + G * (y0 - s[1]) + 0.10f * (y0 - s[1]);
        float y2 = s[2] + G * (y1 - s[2]);
        float y3 = s[3] + G * (y2 - s[3]);
        s[0] = fm_flush(2.0f * y0 - s[0]);
        s[1] = fm_flush(2.0f * y1 - s[1]);
        s[2] = fm_flush(2.0f * y2 - s[2]);
        s[3] = fm_flush(2.0f * y3 - s[3]);
        return y3 * (1.0f + 0.25f * res);
    }
    case SG2_FLT_HP: {
        float v3 = x - s[1];
        float v1 = a1 * s[0] + a2 * v3;
        float v2 = s[1] + a2 * s[0] + a3 * v3;
        s[0] = fm_flush(2.0f * v1 - s[0]);
        s[1] = fm_flush(2.0f * v2 - s[1]);
        return x - k_res * v1 - v2;
    }
    case SG2_FLT_BP: {
        float v3 = x - s[1];
        float v1 = a1 * s[0] + a2 * v3;
        float v2 = s[1] + a2 * s[0] + a3 * v3;
        s[0] = fm_flush(2.0f * v1 - s[0]);
        s[1] = fm_flush(2.0f * v2 - s[1]);
        return v1 * 1.35f;
    }
    case SG2_FLT_NOTCH: {
        float v3 = x - s[1];
        float v1 = a1 * s[0] + a2 * v3;
        float v2 = s[1] + a2 * s[0] + a3 * v3;
        s[0] = fm_flush(2.0f * v1 - s[0]);
        s[1] = fm_flush(2.0f * v2 - s[1]);
        return x - k_res * v1;
    }
    case SG2_FLT_COMB: {
        if (!comb_buf || !comb_pos) return x;
        uint32_t mask = SG2_COMB_LEN - 1u;
        float dly = fm_clampf(4.0f + (1.0f / (g + 0.015f)) * 3.5f, 4.0f, (float)(SG2_COMB_LEN - 3u));
        float rd = (float)(*comb_pos) - dly;
        while (rd < 0.0f) rd += (float)SG2_COMB_LEN;
        uint32_t r0 = ((uint32_t)rd) & mask;
        uint32_t r1 = (r0 + 1u) & mask;
        float tap = comb_buf[r0] + (comb_buf[r1] - comb_buf[r0]) * (rd - (float)((uint32_t)rd));
        float fb = fm_clampf((2.0f - k_res) * 0.44f, 0.0f, 0.88f);
        float y = fm_tanhf(x + fb * tap);
        if (advance_comb) {
            comb_buf[(*comb_pos) & mask] = y;
            *comb_pos = (*comb_pos + 1u) & mask;
        }
        return 0.65f * y + 0.35f * x;
    }
    case SG2_FLT_WARP: {
        float gw = g * (1.0f + 0.35f * fm_fabsf(fm_clampf(x, -1.5f, 1.5f)));
        float aw1 = 1.0f / (1.0f + gw * (gw + k_res));
        float aw2 = gw * aw1;
        float aw3 = gw * aw2;
        float v3 = fm_tanhf(x) - s[1];
        float v1 = aw1 * s[0] + aw2 * v3;
        float v2 = s[1] + aw2 * s[0] + aw3 * v3;
        s[0] = fm_flush(2.0f * v1 - s[0]);
        s[1] = fm_flush(2.0f * v2 - s[1]);
        return v2;
    }
    }
}

static inline float sg2_waveshape(uint8_t ws_type, float x, float drv, fm_adaa2_t *st)
{
    float g = 1.0f + drv * 3.5f;
    switch (ws_type) {
    default:
    case SG2_WS_OFF:
        return (drv > 0.01f) ? fm_tanh_adaa2(x * (1.0f + drv * 2.2f), st) : x;
    case SG2_WS_TANH:
        return fm_tanh_adaa2(x * g, st);
    case SG2_WS_ASYM: {
        float y = fm_tanh_adaa2(x * g + 0.22f * drv, st);
        return y - 0.14f * drv;
    }
    case SG2_WS_FOLD:
        return fm_fold_adaa2(x * g, st);
    case SG2_WS_SINE:
        return fm_sin_turns(fm_clampf(x * g * 0.25f, -0.75f, 0.75f));
    case SG2_WS_FUZZ: {
        float rect = (x >= 0.0f) ? x : (0.35f * x);
        return fm_tanh_adaa2(rect * g * 1.25f, st);
    }
    }
}

static inline float sg2_env_tick(float *lvl, uint8_t *stage, uint8_t gate, const uint8_t adsr[4])
{
    float a_s = 0.0008f + fm_exp2f((float)adsr[0] * (8.5f / 127.0f) - 10.5f);
    float d_s = 0.0015f + fm_exp2f((float)adsr[1] * (9.0f / 127.0f) - 10.0f);
    float sus = (float)adsr[2] * (1.0f / 127.0f);
    float r_s = 0.0015f + fm_exp2f((float)adsr[3] * (9.0f / 127.0f) - 10.0f);
    if (!gate && *stage != 4u && *stage != 0u) *stage = 4u;
    if (*stage == 1u) {
        *lvl += (1.0f / (a_s * (float)FS)) * (float)CTL;
        if (*lvl >= 1.0f) { *lvl = 1.0f; *stage = 2u; }
    } else if (*stage == 2u) {
        *lvl += (sus - *lvl) * fm_minf(1.0f, (float)CTL / (d_s * (float)FS));
        if (fm_fabsf(*lvl - sus) < 0.002f) { *lvl = sus; *stage = 3u; }
    } else if (*stage == 3u) {
        *lvl = sus;
    } else if (*stage == 4u) {
        *lvl -= *lvl * fm_minf(1.0f, (float)CTL / (r_s * (float)FS));
        if (*lvl < 1e-4f) { *lvl = 0.0f; *stage = 0u; }
    }
    return *lvl;
}

static void sg_render_legacy(track_t *t, voice_t *v, sg_vstate_t *vs, int32_t *out, uint32_t n, const vmod_t *m)
{
    uint32_t ti = (uint32_t)(t - trk) % NTRK;
    uint32_t mode = (uint32_t)clamp(t->p[P_E0], 0, (int32_t)SG2_OSC_N - 1);
    int32_t shp_p = clamp(t->p[P_E1] + ((m->shape - (64 << 8)) >> 8), 0, 127);
    int32_t sub_amt = clamp(t->p[P_E2], 0, 127);
    int32_t unis = clamp(t->p[P_E3], 0, 127);
    float cut_f = fm_clampf((float)t->p[P_E4] + (float)m->cutoff * (1.0f / 256.0f), 0.0f, 127.0f);
    int32_t ci0 = (int32_t)cut_f;
    if (ci0 > 126) ci0 = 126;
    float cfr = cut_f - (float)ci0;
    int32_t res_i = clamp(t->p[P_E5], 0, 127);
    int32_t drv_i = clamp(t->p[P_E6], 0, 127);
    int32_t flt_m = clamp(t->p[P_E7], 0, 127);

    float dph = (float)(m->inc ? m->inc : 1u) * (1.0f / 4294967296.0f);
    float sub_dph = dph * 0.5f;
    uint32_t n_un = (unis >= 24) ? (uint32_t)(2 + ((unis - 24) * 3) / 103) : 1u;
    if (n_un > 5u) n_un = 5u;
    float det_norm = (float)unis * (1.0f / 127.0f);
    float shape01 = (float)shp_p * (1.0f / 127.0f);
    float sub01 = (float)sub_amt * (1.0f / 127.0f);
    float p1_n = (mode == SG2_FM3 || mode == SG2_FM2) ? 0.0f : (sub01 * 2.0f - 1.0f);
    float p2_n = 0.0f;
    float p3_n = (mode == SG2_FM3) ? (sub01 * 2.0f - 1.0f) : 0.0f;

    int stereo_un = (n_un > 1u && mode != SG2_FM3 && mode != SG2_FM2);
    int32_t *vside = stereo_un ? ul_voice_side_ptr() : 0;

    float g_tgt = sg_g_lut[ci0] + (sg_g_lut[ci0 + 1] - sg_g_lut[ci0]) * cfr;
    float k_svf = 2.0f - ((float)res_i * (1.0f / 127.0f)) * 1.90f;
    float g3_tgt = sg_g3_lut[ci0] + (sg_g3_lut[ci0 + 1] - sg_g3_lut[ci0]) * cfr;
    float drv_scl = 1.0f + ((float)drv_i * (1.0f / 127.0f)) * 2.5f;

    uint8_t f2_t = ul_ext.duell[ti].f2_type;
    uint8_t it1 = (uint8_t)t->p[P_ITYPE];
    uint8_t it2 = ul_ext.ins2[ti].type;
    uint8_t is_mono = (t->p[P_VOICE] == 1 || t->p[P_VOICE] == 2);
    float f2_comp = (f2_t == 15u) ? 0.72f
                  : (f2_t == 8u)  ? 1.50f
                  : (f2_t == 5u || f2_t == 7u || f2_t == 14u) ? 1.35f
                  : (f2_t == 13u) ? 1.25f
                  : (f2_t == 3u)  ? 1.15f : 1.0f;
    float it_comp = (it1 == 40u) ? 0.75f
                  : (it1 == 33u) ? 0.80f
                  : (it1 == 38u) ? 1.55f
                  : (it1 == 18u || it1 == 19u || it1 == 37u) ? 1.35f
                  : 1.0f;
    float it2_comp = (it2 == 18u || it2 == 19u) ? 1.20f : 1.0f;
    float pre_comp = fm_clampf(f2_comp * it_comp * it2_comp, 0.65f, 1.65f);
    float post_scl = is_mono ? 34000.0f : 28000.0f;

    float w_lp = 0.0f, w_bp = 0.0f, w_hp = 0.0f;
    if (flt_m < 43) {
        float m1 = (float)flt_m * (1.0f / 42.0f);
        w_lp = 1.0f - m1;
        w_bp = m1;
    } else {
        float m2 = (float)(flt_m - 43) * (1.0f / 84.0f);
        w_bp = 1.0f - m2;
        w_hp = m2;
    }
    int use_res_v2 = (res_i > 48);
    float bp_comp = 1.0f + 0.55f * w_bp;
    float inv_n = (n > 0u) ? (1.0f / (float)n) : 1.0f;
    float agc = fm_clampf(vs->agc_g, 0.75f, 2.0f);
    float agc_tgt = fm_clampf(vs->agc_tgt, 0.75f, 2.0f);
    float dagc = (agc_tgt - agc) * inv_n;
    float blk_sq = 0.0f;

    sg_scene_st_t *sc = &vs->sc[0];
    if (!sc->flt_init) {
        sc->g1_prev = g_tgt;
        sc->g2_prev = g3_tgt;
        sc->flt_init = 1u;
    }
    float g_cur = sc->g1_prev;
    float g3_cur = sc->g2_prev;
    float dg_step = (g_tgt - g_cur) * inv_n;
    float dg3_step = (g3_tgt - g3_cur) * inv_n;
    float s1 = sc->f1_s[0][0], s2 = sc->f1_s[0][1], s3 = sc->f1_s[0][2];
    float ss1 = sc->f1_s[1][0], ss2 = sc->f1_s[1][1], ss3 = sc->f1_s[1][2];

    uint32_t i;
    for (i = 0u; i < n; i++) {
        float om = 0.0f, os = 0.0f;
        sg2_osc_step(ti, 0u, 0u, sc, &sc->osc[0], &vs->hiir[0], (uint8_t)mode, dph, n_un, det_norm,
                     shape01, p1_n, p2_n, p3_n, 0.0f, stereo_un, 1, i, &om, &os);

        if (mode != SG2_FM3 && mode != SG2_FM2 && sub_amt > 0) {
            float sub = fm_sin_turns(vs->sub_ph);
            om = om * (1.0f - 0.5f * sub01) + sub * (0.5f * sub01);
            vs->sub_ph = sg2_wrap01(vs->sub_ph + sub_dph);
        }

        float xf = om * drv_scl;
        if (drv_i > 0)
            xf = fm_tanh_adaa2(xf, &vs->adaa_pre[0]);

        float a1 = 1.0f / (1.0f + g_cur * (g_cur + k_svf));
        float a2 = g_cur * a1;
        float a3 = g_cur * a2;
        float v3 = xf - s2;
        float v1 = a1 * s1 + a2 * v3;
        float v2 = s2 + a2 * s1 + a3 * v3;
        s1 = 2.0f * v1 - s1;
        s2 = 2.0f * v2 - s2;
        s3 += g3_cur * (v2 - s3);
        float lp = use_res_v2 ? v2 : s3;
        float bp = v1;
        float hp = xf - k_svf * v1 - v2;
        float fout = (w_lp * lp + w_bp * bp + w_hp * hp) * bp_comp;
        blk_sq += fout * fout;
        float sig_m = fout * pre_comp;
        float y_drv = (drv_i > 0) ? fm_tanh_adaa2(sig_m, &vs->adaa_out[0]) : sg2_soft_limit(sig_m);
        float y_lim = sg2_soft_limit(y_drv * agc);
        int32_t samp = (int32_t)(y_lim * post_scl);
        if (samp > 65200) samp = 65200;
        else if (samp < -65200) samp = -65200;

        int32_t amp = amp_at(m, i);
        int32_t v_m = VOICE_OUT(samp, amp, 0);
        float fi = 1.0f, fo = 0.0f;
        if (vs->fade_pos < vs->fade_len) {
            fi = (float)vs->fade_pos / (float)vs->fade_len;
            fo = 1.0f - fi;
        }
        float fm_out = (float)v_m * fi + vs->steal_m * fo;
        out[i] += (int32_t)fm_out;
        vs->last_m = fm_out;

        if (stereo_un) {
            float xs = os * drv_scl;
            if (drv_i > 0)
                xs = fm_tanh_adaa2(xs, &vs->adaa_pre[1]);
            float sv3 = xs - ss2;
            float sv1 = a1 * ss1 + a2 * sv3;
            float sv2 = ss2 + a2 * ss1 + a3 * sv3;
            ss1 = 2.0f * sv1 - ss1;
            ss2 = 2.0f * sv2 - ss2;
            ss3 += g3_cur * (sv2 - ss3);
            float slp = use_res_v2 ? sv2 : ss3;
            float shp = xs - k_svf * sv1 - sv2;
            float sfout = (w_lp * slp + w_bp * sv1 + w_hp * shp) * bp_comp;
            float sig_s = sfout * pre_comp;
            float ys_drv = (drv_i > 0) ? fm_tanh_adaa2(sig_s, &vs->adaa_out[1]) : sg2_soft_limit(sig_s);
            float ys = sg2_soft_limit(ys_drv * agc);
            int32_t ssamp = (int32_t)(ys * post_scl);
            if (ssamp > 65200) ssamp = 65200;
            else if (ssamp < -65200) ssamp = -65200;
            int32_t v_s = VOICE_OUT(ssamp, amp, 0);
            float fs_out = (float)v_s * fi + vs->steal_s * fo;
            vside[i] = (int32_t)fs_out;
            vs->last_s = fs_out;
        } else {
            vs->last_s = 0.0f;
        }
        if (vs->fade_pos < vs->fade_len)
            vs->fade_pos++;
        agc += dagc;
        g_cur += dg_step;
        g3_cur += dg3_step;
    }

    if (stereo_un)
        ul_voice_side_commit();

    {
        float blk_ms = blk_sq * inv_n;
        if (!(blk_ms >= 0.0f && blk_ms <= 64.0f)) blk_ms = 0.04f;
        if (v->gate && v->stage != 3u && v->stage != 4u && blk_ms > 0.002f) {
            float rsq = (vs->rms_sq >= 0.0f && vs->rms_sq <= 64.0f) ? vs->rms_sq : 0.04f;
            rsq = fm_flush(rsq + 0.16f * (blk_ms - rsq));
            vs->rms_sq = rsq;
            float rms_est = fm_sqrtf(rsq + 1e-6f);
            float tgt = 0.34f / (rms_est > 0.08f ? rms_est : 0.08f);
            vs->agc_tgt = fm_clampf(tgt, 0.75f, 1.45f);
        } else {
            vs->agc_tgt = fm_clampf(vs->agc_tgt + 0.05f * (1.10f - vs->agc_tgt), 0.75f, 1.45f);
        }
        vs->agc_g = (agc >= 0.0f && agc <= 4.0f) ? fm_clampf(fm_flush(agc), 0.75f, 1.45f) : 1.10f;
    }

    sc->f1_s[0][0] = (s1 >= -12.0f && s1 <= 12.0f) ? fm_flush(s1) : 0.0f;
    sc->f1_s[0][1] = (s2 >= -12.0f && s2 <= 12.0f) ? fm_flush(s2) : 0.0f;
    sc->f1_s[0][2] = (s3 >= -12.0f && s3 <= 12.0f) ? fm_flush(s3) : 0.0f;
    sc->f1_s[1][0] = (ss1 >= -12.0f && ss1 <= 12.0f) ? fm_flush(ss1) : 0.0f;
    sc->f1_s[1][1] = (ss2 >= -12.0f && ss2 <= 12.0f) ? fm_flush(ss2) : 0.0f;
    sc->f1_s[1][2] = (ss3 >= -12.0f && ss3 <= 12.0f) ? fm_flush(ss3) : 0.0f;
    sc->g1_prev = g_tgt;
    sc->g2_prev = g3_tgt;
}

static void sg_render_scene(
    uint32_t ti, uint32_t sc_idx, const ul_sx2_scene_t *cfg, sg_scene_st_t *st,
    uint8_t gate, float base_dph, float cut_mod_127, float shp_mod, uint32_t n,
    float *out_l, float *out_r)
{
    uint32_t o, i;
    float inv_n = (n > 0u) ? (1.0f / (float)n) : 1.0f;
    float aeg0 = st->aeg_lvl;
    float feg0 = st->feg_lvl;
    float aeg1 = sg2_env_tick(&st->aeg_lvl, &st->aeg_stage, gate, cfg->aeg);
    float feg1 = sg2_env_tick(&st->feg_lvl, &st->feg_stage, gate, cfg->feg);
    float aeg_cur = aeg0;
    float daeg = (aeg1 - aeg0) * inv_n;
    float feg_cur = feg0;
    float dfeg = (feg1 - feg0) * inv_n;

    /* Scene pitch & subtle drift */
    float sc_semi = (float)cfg->pitch_semi;
    float drift_amt = (float)cfg->drift * (1.0f / 127.0f) * 0.12f;
    st->drift_ph = sg2_wrap01(st->drift_ph + 0.00025f);
    float drift_st = drift_amt * fm_sin_turns(st->drift_ph);
    float sc_mul = fm_exp2f((sc_semi + drift_st) * (1.0f / 12.0f));

    float osc_dph[3], osc_lvl[3], osc_shp[3], osc_p1[3], osc_p2[3], osc_p3[3], osc_det[3];
    float lvl_sum = 0.0f;
    for (o = 0u; o < 3u; o++) {
        const ul_sx2_osc_t *oc = &cfg->osc[o];
        if (!oc->active || oc->level == 0u) {
            osc_lvl[o] = 0.0f;
            osc_dph[o] = 0.0f;
            continue;
        }
        float semi = (float)oc->pitch + (float)oc->fine * 0.01f;
        osc_dph[o] = fm_clampf(base_dph * sc_mul * fm_exp2f(semi * (1.0f / 12.0f)), 1e-6f, 0.48f);
        osc_lvl[o] = (float)oc->level * (1.0f / 127.0f);
        lvl_sum += osc_lvl[o];
        osc_shp[o] = fm_clampf(((float)oc->shape + 64.0f) * (1.0f / 127.0f) + shp_mod * 0.5f, 0.0f, 1.0f);
        osc_p1[o]  = (float)oc->p1 * (1.0f / 64.0f);
        osc_p2[o]  = (float)oc->p2 * (1.0f / 64.0f);
        osc_p3[o]  = (float)oc->p3 * (1.0f / 64.0f);
        osc_det[o] = (float)oc->unison_det * (1.0f / 127.0f);
    }
    float osc_norm = (lvl_sum > 1.0f) ? fm_rsqrtf(lvl_sum) : 1.0f;

    float fm_dep = (float)cfg->fm_depth * (1.0f / 127.0f) * 0.42f;
    float ns_lvl = (float)cfg->noise_lvl * (1.0f / 127.0f) * 0.55f;
    float ns_lp_c = fm_clampf(0.05f + 0.90f * ((float)cfg->noise_col * (1.0f / 127.0f)), 0.05f, 0.95f);

    float c1 = (float)cfg->flt1_cut + cut_mod_127 + ((float)cfg->flt1_env * feg1);
    float c2 = (float)cfg->flt2_cut + cut_mod_127 + ((float)cfg->flt2_env * feg1);
    float g1_tgt = sg2_cutoff_g(c1);
    float g2_tgt = sg2_cutoff_g(c2);
    if (!st->flt_init) {
        float c1_0 = (float)cfg->flt1_cut + cut_mod_127 + ((float)cfg->flt1_env * feg0);
        float c2_0 = (float)cfg->flt2_cut + cut_mod_127 + ((float)cfg->flt2_env * feg0);
        st->g1_prev = sg2_cutoff_g(c1_0);
        st->g2_prev = sg2_cutoff_g(c2_0);
        st->flt_init = 1u;
    }
    float g1_cur = st->g1_prev;
    float g2_cur = st->g2_prev;
    float dg1 = (g1_tgt - g1_cur) * inv_n;
    float dg2 = (g2_tgt - g2_cur) * inv_n;
    float k1 = 2.0f - ((float)cfg->flt1_res * (1.0f / 127.0f)) * 1.90f;
    float k2 = 2.0f - ((float)cfg->flt2_res * (1.0f / 127.0f)) * 1.90f;
    float bal = ((float)cfg->flt_bal + 64.0f) * (1.0f / 127.0f);
    float ws_drv = (float)cfg->ws_drive * (1.0f / 127.0f);

    for (i = 0u; i < n; i++) {
        float om[3] = {0.0f, 0.0f, 0.0f}, os[3] = {0.0f, 0.0f, 0.0f};
        /* Render Osc 2 & Osc 1 first if feeding Osc 0/1 via Cross-FM */
        if (osc_lvl[2] > 0.0f) {
            sg2_osc_step(ti, sc_idx, 2u, st, &st->osc[2], NULL, cfg->osc[2].type, osc_dph[2],
                         cfg->osc[2].unison_v, osc_det[2], osc_shp[2], osc_p1[2], osc_p2[2], osc_p3[2],
                         0.0f, 1, 1, i, &om[2], &os[2]);
        }
        if (osc_lvl[1] > 0.0f) {
            float fm2 = (cfg->osc_fm_mode == SG2_FM_3TO2) ? (om[2] * fm_dep) : 0.0f;
            sg2_osc_step(ti, sc_idx, 1u, st, &st->osc[1], &st->hiir[1], cfg->osc[1].type, osc_dph[1],
                         cfg->osc[1].unison_v, osc_det[1], osc_shp[1], osc_p1[1], osc_p2[1], osc_p3[1],
                         fm2, 1, 1, i, &om[1], &os[1]);
        }
        if (osc_lvl[0] > 0.0f) {
            float fm1 = (cfg->osc_fm_mode == SG2_FM_2TO1) ? (om[1] * fm_dep) : 0.0f;
            sg2_osc_step(ti, sc_idx, 0u, st, &st->osc[0], &st->hiir[0], cfg->osc[0].type, osc_dph[0],
                         cfg->osc[0].unison_v, osc_det[0], osc_shp[0], osc_p1[0], osc_p2[0], osc_p3[0],
                         fm1, 1, 1, i, &om[0], &os[0]);
        }

        /* Symmetric L/R oscillator summing with exact mid/side balance */
        float mix_l = ((om[0] - 0.72f * os[0]) * osc_lvl[0]
                     + (om[1] + 0.72f * os[1]) * osc_lvl[1]
                     + (om[2] - 0.72f * os[2]) * osc_lvl[2]) * osc_norm;
        float mix_r = ((om[0] + 0.72f * os[0]) * osc_lvl[0]
                     + (om[1] - 0.72f * os[1]) * osc_lvl[1]
                     + (om[2] + 0.72f * os[2]) * osc_lvl[2]) * osc_norm;

        if (cfg->osc_fm_mode == SG2_FM_RING && osc_lvl[0] > 0.0f && osc_lvl[1] > 0.0f) {
            float rm = om[0] * om[1] * osc_lvl[0] * osc_lvl[1];
            mix_l = mix_l * (1.0f - fm_dep) + rm * (1.5f * fm_dep);
            mix_r = mix_r * (1.0f - fm_dep) + rm * (1.5f * fm_dep);
        }

        if (ns_lvl > 0.001f) {
            float nr = sg2_randf(&st->osc[0].rng);
            st->noise_lp[0] += ns_lp_c * (nr - st->noise_lp[0]);
            mix_l += st->noise_lp[0] * ns_lvl;
            mix_r += st->noise_lp[0] * ns_lvl;
        }

        float yl = mix_l, yr = mix_r;
        float g1 = g1_cur, g2 = g2_cur;
        switch (cfg->flt_cfg) {
        default:
        case SG2_FCFG_SER1: /* Osc -> F1 -> WS -> F2 */
            yl = sg2_filter_run(cfg->flt1_type, yl, g1, k1, st->f1_s[0], st->comb_buf, &st->comb_pos, 1);
            yr = sg2_filter_run(cfg->flt1_type, yr, g1, k1, st->f1_s[1], st->comb_buf, &st->comb_pos, 0);
            yl = sg2_waveshape(cfg->ws_type, yl, ws_drv, &st->adaa_ws[0]);
            yr = sg2_waveshape(cfg->ws_type, yr, ws_drv, &st->adaa_ws[1]);
            yl = sg2_filter_run(cfg->flt2_type, yl, g2, k2, st->f2_s[0], st->comb_buf, &st->comb_pos, 0);
            yr = sg2_filter_run(cfg->flt2_type, yr, g2, k2, st->f2_s[1], st->comb_buf, &st->comb_pos, 0);
            break;
        case SG2_FCFG_SER2: /* Osc -> WS -> F1 -> F2 */
            yl = sg2_waveshape(cfg->ws_type, yl, ws_drv, &st->adaa_ws[0]);
            yr = sg2_waveshape(cfg->ws_type, yr, ws_drv, &st->adaa_ws[1]);
            yl = sg2_filter_run(cfg->flt1_type, yl, g1, k1, st->f1_s[0], st->comb_buf, &st->comb_pos, 1);
            yr = sg2_filter_run(cfg->flt1_type, yr, g1, k1, st->f1_s[1], st->comb_buf, &st->comb_pos, 0);
            yl = sg2_filter_run(cfg->flt2_type, yl, g2, k2, st->f2_s[0], st->comb_buf, &st->comb_pos, 0);
            yr = sg2_filter_run(cfg->flt2_type, yr, g2, k2, st->f2_s[1], st->comb_buf, &st->comb_pos, 0);
            break;
        case SG2_FCFG_SER3: /* Osc -> F1 -> F2 -> WS */
            yl = sg2_filter_run(cfg->flt1_type, yl, g1, k1, st->f1_s[0], st->comb_buf, &st->comb_pos, 1);
            yr = sg2_filter_run(cfg->flt1_type, yr, g1, k1, st->f1_s[1], st->comb_buf, &st->comb_pos, 0);
            yl = sg2_filter_run(cfg->flt2_type, yl, g2, k2, st->f2_s[0], st->comb_buf, &st->comb_pos, 0);
            yr = sg2_filter_run(cfg->flt2_type, yr, g2, k2, st->f2_s[1], st->comb_buf, &st->comb_pos, 0);
            yl = sg2_waveshape(cfg->ws_type, yl, ws_drv, &st->adaa_ws[0]);
            yr = sg2_waveshape(cfg->ws_type, yr, ws_drv, &st->adaa_ws[1]);
            break;
        case SG2_FCFG_DUAL: /* Parallel F1 || F2 -> WS */
        case SG2_FCFG_PARW: {
            float in_l = yl, in_r = yr;
            if (cfg->flt_cfg == SG2_FCFG_PARW) {
                in_l = sg2_waveshape(cfg->ws_type, in_l, ws_drv, &st->adaa_ws[0]);
                in_r = sg2_waveshape(cfg->ws_type, in_r, ws_drv, &st->adaa_ws[1]);
            }
            float f1l = sg2_filter_run(cfg->flt1_type, in_l, g1, k1, st->f1_s[0], st->comb_buf, &st->comb_pos, 1);
            float f1r = sg2_filter_run(cfg->flt1_type, in_r, g1, k1, st->f1_s[1], st->comb_buf, &st->comb_pos, 0);
            float f2l = sg2_filter_run(cfg->flt2_type, in_l, g2, k2, st->f2_s[0], st->comb_buf, &st->comb_pos, 0);
            float f2r = sg2_filter_run(cfg->flt2_type, in_r, g2, k2, st->f2_s[1], st->comb_buf, &st->comb_pos, 0);
            yl = f1l * (1.0f - bal) + f2l * bal;
            yr = f1r * (1.0f - bal) + f2r * bal;
            if (cfg->flt_cfg == SG2_FCFG_DUAL) {
                yl = sg2_waveshape(cfg->ws_type, yl, ws_drv, &st->adaa_ws[0]);
                yr = sg2_waveshape(cfg->ws_type, yr, ws_drv, &st->adaa_ws[1]);
            }
            break;
        }
        case SG2_FCFG_STER: /* L->F1, R->F2 -> WS */
            yl = sg2_filter_run(cfg->flt1_type, yl, g1, k1, st->f1_s[0], st->comb_buf, &st->comb_pos, 1);
            yr = sg2_filter_run(cfg->flt2_type, yr, g2, k2, st->f2_s[1], st->comb_buf, &st->comb_pos, 0);
            yl = sg2_waveshape(cfg->ws_type, yl, ws_drv, &st->adaa_ws[0]);
            yr = sg2_waveshape(cfg->ws_type, yr, ws_drv, &st->adaa_ws[1]);
            break;
        case SG2_FCFG_RING: {
            float f1l = sg2_filter_run(cfg->flt1_type, yl, g1, k1, st->f1_s[0], st->comb_buf, &st->comb_pos, 1);
            float f1r = sg2_filter_run(cfg->flt1_type, yr, g1, k1, st->f1_s[1], st->comb_buf, &st->comb_pos, 0);
            float f2l = sg2_filter_run(cfg->flt2_type, yl, g2, k2, st->f2_s[0], st->comb_buf, &st->comb_pos, 0);
            float f2r = sg2_filter_run(cfg->flt2_type, yr, g2, k2, st->f2_s[1], st->comb_buf, &st->comb_pos, 0);
            yl = sg2_waveshape(cfg->ws_type, 0.5f * (f1l + f2l) + 0.6f * f1l * f2l, ws_drv, &st->adaa_ws[0]);
            yr = sg2_waveshape(cfg->ws_type, 0.5f * (f1r + f2r) + 0.6f * f1r * f2r, ws_drv, &st->adaa_ws[1]);
            break;
        }
        case SG2_FCFG_WIDE: {
            float mid  = sg2_filter_run(cfg->flt1_type, 0.5f * (yl + yr), g1, k1, st->f1_s[0], st->comb_buf, &st->comb_pos, 1);
            float side = sg2_filter_run(cfg->flt2_type, 0.5f * (yl - yr), g2, k2, st->f2_s[0], st->comb_buf, &st->comb_pos, 0);
            yl = sg2_waveshape(cfg->ws_type, mid + side, ws_drv, &st->adaa_ws[0]);
            yr = sg2_waveshape(cfg->ws_type, mid - side, ws_drv, &st->adaa_ws[1]);
            break;
        }
        }

        out_l[i] = yl * aeg_cur;
        out_r[i] = yr * aeg_cur;
        aeg_cur += daeg;
        feg_cur += dfeg;
        g1_cur += dg1;
        g2_cur += dg2;
    }
    (void)feg_cur;
    st->g1_prev = g1_tgt;
    st->g2_prev = g2_tgt;
}

static void sg_render_dual_scene(track_t *t, voice_t *v, sg_vstate_t *vs, int32_t *out, uint32_t n, const vmod_t *m)
{
    uint32_t ti = (uint32_t)(t - trk) % NTRK;
    const ul_sx2_cfg_t *cfg = &ul_sx2_cfg[ti];
    float dph = (float)(m->inc ? m->inc : 1u) * (1.0f / 4294967296.0f);
    sg2_ensure_base(t);
    float cut_mod = (float)(t->p[P_E4] - (int32_t)ul_sx2_base_e4[ti]) * 0.6f + (float)(m->cutoff >> 8) * 0.5f;
    float shp_mod = (float)(t->p[P_E1] - (int32_t)ul_sx2_base_e1[ti]) * (1.0f / 127.0f) + (float)(m->shape - (64 << 8)) * (1.0f / 32768.0f);

    float gA = 1.0f, gB = 0.0f;
    if (cfg->scene_mode == SG2_SC_DUAL) {
        float mix = (float)cfg->scene_mix * (1.0f / 127.0f);
        gA = fm_cosf(mix * (0.5f * FM_PI));
        gB = fm_sinf(mix * (0.5f * FM_PI));
    } else if (cfg->scene_mode == SG2_SC_KEYSPLIT) {
        if (v->note >= cfg->split_key) { gA = 0.0f; gB = 1.0f; }
    } else if (cfg->scene_mode == SG2_SC_CHSPLIT) {
        uint8_t ch = song.mch[ti];
        if ((ch < 16u && ch >= 8u) || (ch >= 16u && v->vel >= 64u)) { gA = 0.0f; gB = 1.0f; }
    }

    float al[CTL], ar[CTL], bl[CTL], br[CTL];
    uint32_t i;
    if (gA > 0.001f)
        sg_render_scene(ti, 0u, &cfg->scene[0], &vs->sc[0], v->gate, dph, cut_mod, shp_mod, n, al, ar);
    else
        for (i = 0u; i < n; i++) al[i] = ar[i] = 0.0f;

    if (gB > 0.001f)
        sg_render_scene(ti, 1u, &cfg->scene[1], &vs->sc[1], v->gate, dph, cut_mod, shp_mod, n, bl, br);
    else
        for (i = 0u; i < n; i++) bl[i] = br[i] = 0.0f;

    int32_t *vside = ul_voice_side_ptr();
    float inv_n = (n > 0u) ? (1.0f / (float)n) : 1.0f;
    float agc = fm_clampf(vs->agc_g, 0.75f, 2.0f);
    float agc_tgt = fm_clampf(vs->agc_tgt, 0.75f, 2.0f);
    float dagc = (agc_tgt - agc) * inv_n;
    float blk_sq = 0.0f;
    int any_side = 0;
    uint8_t f2_t = ul_ext.duell[ti].f2_type;
    uint8_t is_mono = (t->p[P_VOICE] == 1 || t->p[P_VOICE] == 2);
    float f2_comp = (f2_t == 8u) ? 1.45f
                  : (f2_t == 5u || f2_t == 7u || f2_t == 14u) ? 1.30f
                  : (f2_t == 13u) ? 1.20f : 1.0f;
    float pre_drv = fm_clampf(0.85f * f2_comp, 0.75f, 1.45f);
    float post_scl = is_mono ? 34000.0f : 28000.0f;

    for (i = 0u; i < n; i++) {
        float fl = al[i] * gA + bl[i] * gB;
        float fr = ar[i] * gA + br[i] * gB;
        float mid  = 0.5f * (fl + fr);
        float side = 0.5f * (fr - fl);
        blk_sq += mid * mid;

        float ym = sg2_soft_limit(mid * agc * pre_drv);
        float ys = sg2_soft_limit(side * agc * pre_drv);
        int32_t samp = clamp((int32_t)(ym * post_scl), -65200, 65200);
        int32_t ssmp = clamp((int32_t)(ys * post_scl), -65200, 65200);
        int32_t amp = amp_at(m, i);
        int32_t v_m = VOICE_OUT(samp, amp, 0);
        int32_t v_s = VOICE_OUT(ssmp, amp, 0);
        float fi = 1.0f, fo = 0.0f;
        if (vs->fade_pos < vs->fade_len) {
            fi = (float)vs->fade_pos / (float)vs->fade_len;
            fo = 1.0f - fi;
            vs->fade_pos++;
        }
        float fm_out = (float)v_m * fi + vs->steal_m * fo;
        float fs_out = (float)v_s * fi + vs->steal_s * fo;
        out[i] += (int32_t)fm_out;
        vside[i] = (int32_t)fs_out;
        vs->last_m = fm_out;
        vs->last_s = fs_out;
        if ((int32_t)fs_out != 0) any_side = 1;
        agc += dagc;
    }
    if (any_side)
        ul_voice_side_commit();

    {
        float blk_ms = blk_sq * inv_n;
        float max_aeg = (vs->sc[0].aeg_lvl > vs->sc[1].aeg_lvl) ? vs->sc[0].aeg_lvl : vs->sc[1].aeg_lvl;
        if (!(blk_ms >= 0.0f && blk_ms <= 64.0f)) blk_ms = 0.04f;
        if (v->gate && max_aeg >= 0.25f && blk_ms > 0.002f) {
            float rsq = (vs->rms_sq >= 0.0f && vs->rms_sq <= 64.0f) ? vs->rms_sq : 0.04f;
            rsq = fm_flush(rsq + 0.16f * (blk_ms - rsq));
            vs->rms_sq = rsq;
            float rms_est = fm_sqrtf(rsq + 1e-6f);
            float tgt = 0.34f / (rms_est > 0.08f ? rms_est : 0.08f);
            vs->agc_tgt = fm_clampf(tgt, 0.75f, 1.45f);
        } else {
            vs->agc_tgt = fm_clampf(vs->agc_tgt + 0.05f * (1.10f - vs->agc_tgt), 0.75f, 1.45f);
        }
        vs->agc_g = (agc >= 0.0f && agc <= 4.0f) ? fm_clampf(fm_flush(agc), 0.75f, 1.45f) : 1.10f;
    }
}

static void sg_render(track_t *t, voice_t *v, int32_t *out, uint32_t n, const vmod_t *m)
{
    uint32_t ti = (uint32_t)(t - trk) % NTRK;
    uint32_t vi = (uint32_t)(v - t->v) % NVOICE;
    sg_vstate_t *vs = &sg_v[ti][vi];

    if (n > CTL) n = CTL;
    sg_ensure_luts();

    if (ul_sx2_active[ti])
        sg_render_dual_scene(t, v, vs, out, n, m);
    else
        sg_render_legacy(t, v, vs, out, n, m);
}

#include "ul_surge_pack.h"

static const preset_t SURGE_PRESETS[] = {
    { "INIT",      { SG_CLAS,  0,   0,   0, 120,   0,   0,   0 }, { 0,  64, 127,  40 }, 0, 0, FX(0,  0,  0,  0), PAT(0) },
    { "SURGE REESE BASS",  { SG_CLAS, 44,  68,  96,  62,  34,  48,   0 }, { 4,  88, 127,  52 }, 18, 1, FX(14, 24, 30,  0), PAT(2) },
    { "MODERN SYNC LEAD",{ SG_MODRN,72,  24,  48,  94,  52,  42,   0 }, { 0,  72, 108,  48 }, 24, 0, FX(0,  0,  0,  0), PAT(4) },
    { "WINDOW VOX CHOIR", { SG_WINDW,58,  20,  40, 104,  38,  16,   0 }, {48,  86, 118,  72 }, 12, 0, FX(0, 28, 36,  0), PAT(5) },
    { "ALIAS METAL BELL", { SG_ALIAS,64,  18,  52, 110,  44,  32,   0 }, { 0,  68,  68,  56 }, 16, 0, FX(8, 12,  0,  0), PAT(3) },
    { "FM3 CRYSTAL BELLS", { SG_FM3,  84,  28,  32, 118,  12,   8,   0 }, { 0,  82,  48,  78 }, 14, 0, FX(4, 32, 44,  0), PAT(7) },
    { "WAVETABLE ACID",   { SG_WTBL, 76,  42,  18,  48,  84,  68,   0 }, { 0,  54,  48,  34 }, 46, 1, FX(8,  0,  0,  0), PAT(1) },
    { "CLASSIC PWM STRINGS",  { SG_CLAS, 88,  36,  72,  96,  24,  18,   0 }, {22,  82, 116,  68 }, 14, 0, FX(6, 24, 34,  0), PAT(5) },
    { "HYPER SAW", { SG_CLAS, 16,  32, 114, 108,  26,  36,   0 }, { 6,  76, 120,  56 }, 20, 0, FX(0, 20, 38,  0), PAT(4) },
    { "SUB PUNCH", { SG_MODRN,18, 104,  20,  56,  32,  56,   0 }, { 0,  52,  68,  32 }, 22, 1, FX(0,  0,  0,  0), PAT(8) },
    { "FORMANT CHOIR PAD", { SG_WINDW,44,  38,  84,  88,  30,  14,   0 }, {24,  96, 116,  86 }, 16, 0, FX(6, 32, 54,  0), PAT(5) },
    { "CYBER PLUCK", { SG_ALIAS,42,  48,  36,  92,  48,  44,   0 }, { 0,  72,  58,  42 }, 36, 0, FX(8, 12,  0,  0), PAT(3) },
    { "GLASS KEY", { SG_FM3,  56,  32,  24, 114,  10,  20,   0 }, { 0,  74,  76,  60 }, 12, 0, FX(0,  0,  0,  0), PAT(6) },
    { "DARK DRIFT PAD", { SG_WTBL, 32,  58,  78,  58,  40,  40,   0 }, {48,  90, 114,  82 }, 18, 0, FX(0, 24, 48,  0), PAT(5) },
    { "WARP LEAD", { SG_MODRN,92,  44,  64, 102,  58,  52,  16 }, { 0,  72, 114,  42 }, 22, 0, FX(0, 28, 32,  0), PAT(4) },
    { "VOWEL CHORD PAD", { SG_WINDW,68,  36,  76,  98,  46,  32,  18 }, {12,  82, 112,  64 }, 16, 0, FX(0, 30, 40,  0), PAT(6) },
    { "BANDPASS SWEEP",  { SG_CLAS, 52,  48,  82,  64,  68,  44,  28 }, {12,  78, 104,  58 }, 18, 0, FX(0,  0,  0,  0), PAT(3) },
    { "FM3 SYNTH BRASS", { SG_FM3,  68,  44,  48,  90,  22,  28,   0 }, {14,  68, 108,  46 }, 28, 0, FX(0,  0,  0,  0), PAT(4) },
    { "METALLIC PLUCK",  { SG_ALIAS,88,  38,  28, 104,  56,  52,  14 }, { 0,  72,  54,  44 }, 22, 0, FX(10, 14,  0,  0), PAT(3) },
    { "HOOVER WAVETABLE",  { SG_WTBL, 98,  64, 118, 100,  38,  46,   0 }, {18,  80, 112,  62 }, 20, 0, FX(0, 22, 34,  0), PAT(4) },
    { "HIGH STAB", { SG_MODRN,60,  46,  92,  62,  36,  48,  52 }, { 0,  72,  58,  36 }, 14, 0, FX(10, 26, 36,  0), PAT(6) },
    { "TALK BASS", { SG_WINDW,86,  78,  28,  62,  66,  62,   0 }, { 0,  62,  84,  36 }, 34, 1, FX(0,  0,  0,  0), PAT(2) },
    { "GLITCH FX", { SG_ALIAS,108, 48,  86,  72,  76,  74,  28 }, { 4,  68,  84,  72 }, 18, 0, FX(0, 38, 48,  0), PAT(13) },
    { "AIR CHOIR", { SG_WTBL, 48,  40, 108, 102,  20,  24,  12 }, {42,  92, 118,  88 }, 12, 0, FX(0, 28, 56,  0), PAT(5) },
    { "SURGE TAPE RETRO", { SG_CLAS, 56,  36,  92, 108,  38,  34,   0 }, { 8,  86, 114,  62 }, 24, 0, FX(10, 22, 32,  0), PAT(5) },
    { "SURGE CHORD WARP",  { SG_MODRN,74,  78,  64, 112,  36,  44,   0 }, { 2,  82, 122,  46 }, 28, 1, FX(24, 34, 18,  0), PAT(4) },
    { "SURGE RESO WARP",  { SG_WINDW,68,  32,  56, 116,  30,  46,   0 }, {10,  92, 118,  70 }, 18, 0, FX(0, 26, 44,  0), PAT(5) },
    { "SURGE TRIPLE SAW",  { SG_WTBL, 64,  52,  84, 114,  28,  42,   0 }, {12,  88, 114,  68 }, 22, 0, FX(0, 28, 48,  0), PAT(5) },
    UL_SURGE_PACK_ENTRIES
    /* 120..123 (+4): Jupiter-8 Classic Poly Presets */
    { "JP-8 CLASSIC BRASS", { SG_CLAS, 44,  22,  68,  86,  24,  18,   0 }, {14,  82, 110,  46 }, 28, 0, FX(0, 32, 22, 42), PAT(6) },
    { "JP-8 ENSEMBLE PAD",  { SG_CLAS, 88,  28,  92,  94,  20,  14,   0 }, {38,  96, 118,  84 }, 16, 0, FX(0, 44, 28, 62), PAT(5) },
    { "JP-8 XMOD LEAD",     { SG_MODRN,76,  18,  52, 102,  48,  34,   0 }, { 2,  76, 114,  40 }, 26, 1, FX(6, 24, 28, 36), PAT(4) },
    { "JP-8 OCTAVE PLUCK",  { SG_CLAS, 64,  48,  56,  92,  36,  22,   0 }, { 0,  72,  32,  42 }, 36, 0, FX(0, 26, 30, 46), PAT(3) },
};

static const engine_t ENG_SURGE = {
    .name       = "SURGE",
    .page_title = { "SURGE OSC", "FILT / DRV" },
    .edit = {
        { "MODE",  F_ENUM, 0, SG_MODE_N - 1, 0,   N_SG_MODE, 0 },
        { "SHAPE", F_PCT,  0, 127,           36,  0,         0 },
        { "SUB",   F_PCT,  0, 127,           24,  0,         0 },
        { "UNIS",  F_PCT,  0, 127,           32,  0,         0 },
        { "CUT",   F_PCT,  0, 127,           108, 0,         0 },
        { "RES",   F_PCT,  0, 127,           18,  0,         0 },
        { "DRIVE", F_PCT,  0, 127,           12,  0,         0 },
        { "FLT",   F_PCT,  0, 127,           0,   0,         0 },
    },
    .presets  = SURGE_PRESETS,
    .npresets = NELEM(SURGE_PRESETS),
    .knob     = { P_E1, P_E3, P_E4, P_E5 },
    .poly     = 16u,
    .keep     = 0u,
    .block    = sg2_block,
    .note_on  = sg_note_on,
    .render   = sg_render,
};

#endif /* UNLEASHED_ENG_SURGE_C */
