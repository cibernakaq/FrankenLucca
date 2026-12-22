/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Felucca Unleashed Contributors
 *
 * #63 USER DSP (ENG_USERDSP, ENGI_USERDSP = 63u):
 *   Clean-room Programmable Micro-DSP Synthesizer Core with 8 selectable DSP
 *   topologies (VA-FOLD, PM-BELL, SUPR-WT, PHASE-PD, FORMANT, ADD-TILT,
 *   RING-FM, NOIS-RES), ZDF SVF, tanh drive stage, tone tilt, and live
 *   ED_CRV op 124 parameter / bypass / prog_hash bridge.
 *
 * Zero heap allocations, zero libm calls (uses dsp_float.h), NaN/denormal safe.
 */
#ifndef UNLEASHED_ENG_USERDSP_C
#define UNLEASHED_ENG_USERDSP_C

#include "ul_v100_serum2.h"
#include "../userdsp_wasm.h"
#include "../ul_synth_dsl.c"
#if defined(FL_USERDSP_WASM) && FL_USERDSP_WASM
#include "../../generated/userdsp_wasm_bank.h"
#endif

#define USERDSP_POLY 32u

enum {
    UDSP_VA_FOLD = 0,
    UDSP_PM_BELL,
    UDSP_SUPR_WT,
    UDSP_PHASE_PD,
    UDSP_FORMANT,
    UDSP_ADD_TILT,
    UDSP_RING_FM,
    UDSP_NOIS_RES,
    UDSP_SCRIPT,
    UDSP_WASM,
    UDSP_ALGO_N
};

static const char *const N_UDSP_ALGO[UDSP_ALGO_N] = {
    "VA-FOLD", "PM-BELL", "SUPR-WT", "PHAS-PD", "FORMNT", "ADD-TLT", "RING-FM", "NOISRES", "SCRIPT", "WASM"
};

typedef struct {
    float    ph;
    float    ph2;
    float    ph3;
    float    ph_sub;
    float    svf_s1;
    float    svf_s2;
    float    lp1;
    float    dc_x;
    float    dc_y;
    fm_adaa2_t    adaa_fold;
    fm_adaa2_t    adaa_drv;
    fm_adaa2_t    adaa_out;
    dsp_hiir_2x_t hiir;
    uint32_t rng;
    uint8_t  inited;
} userdsp_vst_t;

typedef struct {
    userdsp_vst_t v[USERDSP_POLY];
} userdsp_mem_t;

#ifdef ENG_MEM_FITS
ENG_MEM_FITS("USERDSP", sizeof(userdsp_mem_t));
#else
_Static_assert(sizeof(userdsp_mem_t) <= 34816u, "USERDSP state over ENG_MEM_PART");
#endif

static inline float udsp_wrap01(float p)
{
    p -= (float)(int32_t)p;
    if (p < 0.0f) p += 1.0f;
    return p;
}

static inline float udsp_blep(float t, float dt)
{
    if (t < dt) {
        float x = t / dt;
        return x + x - x * x - 1.0f;
    }
    if (t > 1.0f - dt) {
        float x = (t - 1.0f) / dt;
        return x * x + x + x + 1.0f;
    }
    return 0.0f;
}

#if defined(FL_USERDSP_WASM) && FL_USERDSP_WASM
static uint8_t  udsp_wasm_p_init[NPART];
static int16_t  udsp_wasm_p_prev[NPART][8];
static uint32_t udsp_wasm_hash_prev[NPART];
static uint32_t udsp_wasm_seq_mask[NPART];
static uint8_t  udsp_wasm_seq_note[NPART][USERDSP_POLY];
static uint8_t  udsp_wasm_seq_gate[NPART][USERDSP_POLY];
static uint8_t  udsp_wasm_bank_loaded[NPART]; /* 0=none/user, 1..UDSP_WASM_BANK_N = factory bank idx+1 */
static uint8_t  udsp_in_midi_event;

static void udsp_wasm_sync_preset(uint32_t p, const track_t *t)
{
    if (p >= NPART || !t) return;
    if (t->p[P_E0] == UDSP_WASM && t->preset >= 22u && t->preset < 22u + UDSP_WASM_BANK_N) {
        uint8_t bi = (uint8_t)(t->preset - 22u);
        if (udsp_wasm_bank_loaded[p] != (uint8_t)(bi + 1u) || !fl_userdsp_wasm_is_loaded(p)) {
            char err[96];
            err[0] = '\0';
            if (fl_userdsp_wasm_load_bytes(p, UDSP_WASM_BANK[bi].wasm, UDSP_WASM_BANK[bi].wasm_len,
                                           UDSP_WASM_BANK[bi].name, UDSP_WASM_BANK[bi].meta,
                                           err, (uint32_t)sizeof(err))) {
                udsp_wasm_bank_loaded[p] = (uint8_t)(bi + 1u);
                fl_userdsp_wasm_set_mode(p, FL_USERDSP_MODE_SYNTH);
                fl_userdsp_wasm_set_bypass(p, 0);
                fl_userdsp_wasm_set_sample_rate(p, (int)FS);
            }
        }
    } else if (t->p[P_E0] != UDSP_WASM && udsp_wasm_bank_loaded[p] != 0u) {
        fl_userdsp_wasm_unload(p);
        udsp_wasm_bank_loaded[p] = 0u;
    }
}
#endif

static void userdsp_note_on(track_t *t, voice_t *v)
{
    uint32_t p = (uint32_t)(t - trk);
    uint32_t vi = (uint32_t)(v - t->v);
    userdsp_mem_t *mem;
    userdsp_vst_t *vs;
    if (p >= NPART || vi >= USERDSP_POLY)
        return;
    ul_sdsl_voice_reset(p, vi, (uint32_t)(v->note * 2654435761u + vi * 97u + 1u));
    if (t->p[P_E0] == UDSP_SCRIPT && !ul_sdsl_prog[p].valid)
        ul_sdsl_load_factory(p, (uint32_t)(t->preset % UL_SDSL_N_FACTORY));
#if defined(FL_USERDSP_WASM) && FL_USERDSP_WASM
    udsp_wasm_sync_preset(p, t);
    if (fl_userdsp_wasm_is_loaded(p) && !udsp_in_midi_event) {
        if ((udsp_wasm_seq_mask[p] & (1u << vi)) && udsp_wasm_seq_gate[p][vi]) {
            fl_userdsp_wasm_push_midi(p, (uint8_t)(0x80u | (p & 0x0Fu)), udsp_wasm_seq_note[p][vi], 0u);
        }
        udsp_wasm_seq_mask[p] |= (1u << vi);
        udsp_wasm_seq_note[p][vi] = (uint8_t)(v->note & 0x7Fu);
        udsp_wasm_seq_gate[p][vi] = 1u;
        fl_userdsp_wasm_push_midi(p, (uint8_t)(0x90u | (p & 0x0Fu)), (uint8_t)(v->note & 0x7Fu),
                                  (uint8_t)(v->vel ? (v->vel & 0x7Fu) : 100u));
    }
#endif
    ul_user_dsp_ensure(p);
    mem = (userdsp_mem_t *)ENG_MEM(p);
    vs = &mem->v[vi];
    vs->ph = 0.0f;
    vs->ph2 = 0.25f;
    vs->ph3 = 0.5f;
    vs->ph_sub = 0.0f;
    vs->svf_s1 = 0.0f;
    vs->svf_s2 = 0.0f;
    vs->lp1 = 0.0f;
    vs->dc_x = 0.0f;
    vs->dc_y = 0.0f;
    fm_adaa2_init(&vs->adaa_fold);
    fm_adaa2_init(&vs->adaa_drv);
    fm_adaa2_init(&vs->adaa_out);
    dsp_hiir_2x_init(&vs->hiir);
    vs->rng = 0x243F6A88u ^ ((vi + 1u) * 0x9E3779B9u) ^ ((uint32_t)v->note * 2654435761u);
    vs->inited = 1u;
}

static void userdsp_render(track_t *t, voice_t *v, int32_t *out, uint32_t n, const vmod_t *m)
{
    uint32_t ti = (uint32_t)(t - trk);
    uint32_t vi = (uint32_t)(v - t->v);
    const int16_t *p = t->p;
    userdsp_mem_t *mem;
    userdsp_vst_t *vs;
    const ul_user_dsp_cfg_t *uc;
    uint32_t algo, i;
    float dt, shape01, mod01, sub01, drv01, tone01, cut01, res01;
    float g_svf, k_svf, a1_s, a2_s, a3_s, lp_a, hash_bias;
    uint8_t bypass;

    if (ti >= NPART || vi >= USERDSP_POLY)
        return;
#if defined(FL_USERDSP_WASM) && FL_USERDSP_WASM
    udsp_wasm_sync_preset(ti, t);
    if (fl_userdsp_wasm_is_loaded(ti))
        return; /* Rendered once per block in userdsp_post() */
#endif
    mem = (userdsp_mem_t *)ENG_MEM(ti);
    vs = &mem->v[vi];
    uc = &ul_user_dsp_cfg[ti];

    if (!vs->inited) {
        vs->ph = vs->ph2 = vs->ph3 = vs->ph_sub = 0.0f;
        vs->svf_s1 = vs->svf_s2 = vs->lp1 = vs->dc_x = vs->dc_y = 0.0f;
        fm_adaa2_init(&vs->adaa_fold);
        fm_adaa2_init(&vs->adaa_drv);
        fm_adaa2_init(&vs->adaa_out);
        dsp_hiir_2x_init(&vs->hiir);
        vs->rng = 0x243F6A88u ^ ((vi + 1u) * 0x9E3779B9u);
        vs->inited = 1u;
    }

    algo = (uint32_t)clamp(p[P_E0], 0, UDSP_ALGO_N - 1);
    shape01 = fm_clampf(((float)p[P_E1] + (m ? (float)(m->shape - (64 << 8)) * (0.5f / 256.0f) : 0.0f)) * (1.0f / 127.0f), 0.0f, 1.0f);
    mod01   = (float)clamp(p[P_E2], 0, 127) * (1.0f / 127.0f);
    sub01   = (float)clamp(p[P_E3], 0, 127) * (1.0f / 127.0f);
    cut01   = fm_clampf(((float)p[P_E4] + (m ? (float)m->cutoff * (1.0f / 256.0f) : 0.0f)) * (1.0f / 127.0f), 0.0f, 1.0f);
    res01   = (float)clamp(p[P_E5], 0, 127) * (1.0f / 127.0f);
    drv01   = (float)clamp(p[P_E6], 0, 127) * (1.0f / 127.0f);
    tone01  = (float)clamp(p[P_E7], 0, 127) * (1.0f / 127.0f);
    bypass  = uc->inited ? uc->bypass : 0u;
    hash_bias = uc->inited ? ((float)(uc->prog_hash & 0x3FFu) * (0.25f / 1024.0f)) : 0.0f;

    /* Base phase increment from Felucca voice allocator (2x oversampled: 88.2 kHz) */
    {
        uint32_t base_inc = (m && m->inc) ? m->inc : 1u;
        float fine_mul = 1.0f + (m ? (float)m->fine * (1.0f / 4096.0f) : 0.0f);
        dt = fm_clampf((float)base_inc * (0.5f / 4294967296.0f) * fine_mul, 0.00005f, 0.225f);
    }

    /* ZDF SVF cutoff (30 Hz .. 16 kHz) & Q at 2x OS */
    {
        float fc = 32.0f * fm_exp2f(cut01 * 9.0f);
        fc = fm_clampf(fc, 30.0f, 16500.0f);
        g_svf = fm_tanf(FM_PI * fc * (1.0f / 88200.0f));
        k_svf = 2.0f - 1.82f * res01;
        a1_s = 1.0f / (1.0f + g_svf * (g_svf + k_svf));
        a2_s = g_svf * a1_s;
        a3_s = g_svf * a2_s;
    }
    lp_a = fm_clampf((0.08f + 0.88f * tone01) * 0.55f, 0.025f, 0.72f);

    float svf_s1 = vs->svf_s1, svf_s2 = vs->svf_s2;
    float lp1 = vs->lp1, dc_x = vs->dc_x, dc_y = vs->dc_y;
    uint32_t rng_s = vs->rng;
    int32_t *vside = ul_voice_side_ptr();
    int has_stereo = (algo == UDSP_SUPR_WT || algo == UDSP_RING_FM || algo == UDSP_PM_BELL);

    for (i = 0u; i < n; i++) {
        float os2x[2], side_acc = 0.0f;
        uint32_t sub;
        for (sub = 0u; sub < 2u; sub++) {
            float src = 0.0f;
            float ph = vs->ph;
            float sub_sig = fm_sin_turns(vs->ph_sub);

            switch (algo) {
            case UDSP_VA_FOLD: {
                float saw = 2.0f * ph - 1.0f - udsp_blep(ph, dt);
                float tri = fm_tri_blamp(ph, dt);
                float raw = saw * (1.0f - 0.45f * mod01) + tri * (0.45f * mod01);
                float folded = bypass ? raw : fm_fold_adaa2(raw * (1.0f + 2.5f * shape01 + hash_bias),
                                                            &vs->adaa_fold);
                src = folded * 0.72f + sub_sig * (0.35f * sub01);
                vs->ph = udsp_wrap01(ph + dt);
                break;
            }
            case UDSP_PM_BELL: {
                float ratio = 1.0f + 1.0f * (float)(int32_t)(1.0f + shape01 * 5.0f) + 0.07f * mod01;
                float m_sig = fm_sin_turns(vs->ph2);
                float car = fm_sin_turns(ph + (0.15f + 1.6f * mod01) * m_sig);
                src = car * 0.78f + sub_sig * (0.28f * sub01);
                if (sub == 0u)
                    side_acc = m_sig * (0.20f * mod01);
                vs->ph = udsp_wrap01(ph + dt);
                vs->ph2 = udsp_wrap01(vs->ph2 + dt * ratio);
                break;
            }
            case UDSP_SUPR_WT: {
                float det = 0.002f + 0.025f * mod01;
                float s1 = 2.0f * ph - 1.0f - udsp_blep(ph, dt);
                float dt2 = fm_clampf(dt * (1.0f + det), 0.00005f, 0.225f);
                float dt3 = fm_clampf(dt * (1.0f - det), 0.00005f, 0.225f);
                float s2 = 2.0f * vs->ph2 - 1.0f - udsp_blep(vs->ph2, dt2);
                float s3 = 2.0f * vs->ph3 - 1.0f - udsp_blep(vs->ph3, dt3);
                float mix = (s1 + (s2 + s3) * (0.35f + 0.65f * shape01)) * 0.48f;
                src = mix + sub_sig * (0.35f * sub01);
                if (sub == 0u)
                    side_acc = (s3 - s2) * (0.28f * (0.35f + 0.65f * shape01));
                vs->ph = udsp_wrap01(ph + dt);
                vs->ph2 = udsp_wrap01(vs->ph2 + dt2);
                vs->ph3 = udsp_wrap01(vs->ph3 + dt3);
                break;
            }
            case UDSP_PHASE_PD: {
                float d = 0.08f + 0.40f * shape01;
                float wp = (ph < d) ? (ph * (0.5f / d)) : (0.5f + (ph - d) * (0.5f / (1.0f - d)));
                float res_ph = udsp_wrap01(ph * (1.0f + 5.0f * mod01));
                float w = 1.0f - ph;
                float cz = fm_sin_turns(wp) * 0.65f + fm_sin_turns(res_ph) * w * (0.45f * mod01);
                src = cz * 0.85f + sub_sig * (0.30f * sub01);
                vs->ph = udsp_wrap01(ph + dt);
                break;
            }
            case UDSP_FORMANT: {
                float f_mul = 2.0f + 7.0f * shape01;
                float win = 0.5f - 0.5f * fm_cosf(FM_TWO_PI * ph);
                float f_osc = fm_sin_turns(ph * f_mul + mod01 * 0.3f * fm_sin_turns(ph * 2.0f));
                src = f_osc * win * 0.90f + sub_sig * (0.35f * sub01);
                vs->ph = udsp_wrap01(ph + dt);
                break;
            }
            case UDSP_ADD_TILT: {
                float tilt = 0.35f + 0.65f * shape01;
                float h1 = fm_sin_turns(ph);
                float h2 = fm_sin_turns(ph * 2.0f) * (0.55f * tilt);
                float h3 = fm_sin_turns(ph * 3.0f) * (0.35f * tilt * (0.5f + 0.5f * mod01));
                float h4 = fm_sin_turns(ph * 4.0f) * (0.22f * tilt * mod01);
                src = (h1 + h2 + h3 + h4) * 0.52f + sub_sig * (0.30f * sub01);
                vs->ph = udsp_wrap01(ph + dt);
                break;
            }
            case UDSP_RING_FM: {
                float c = fm_sin_turns(ph);
                float mod_f = fm_sin_turns(vs->ph2);
                float rm = c * mod_f;
                src = (c * (1.0f - 0.65f * shape01) + rm * (0.75f * shape01 + 0.25f * mod01)) + sub_sig * (0.30f * sub01);
                if (sub == 0u)
                    side_acc = rm * (0.24f * shape01);
                vs->ph = udsp_wrap01(ph + dt);
                vs->ph2 = udsp_wrap01(vs->ph2 + dt * (0.5f + 3.5f * mod01));
                break;
            }
            case UDSP_SCRIPT: {
                float p8[8];
                p8[0] = shape01; p8[1] = mod01; p8[2] = sub01; p8[3] = drv01;
                p8[4] = tone01;  p8[5] = (float)clamp(p[P_LD_FLT], 0, 127) * (1.0f / 127.0f);
                p8[6] = (float)clamp(p[P_LD_SHP], 0, 127) * (1.0f / 127.0f);
                p8[7] = (float)clamp(p[P_REV], 0, 127) * (1.0f / 127.0f);
                float env_v = m ? fm_clampf((float)m->amp0 * (1.0f / 32768.0f), 0.0f, 1.0f) : 1.0f;
                float vel_v = 0.25f + 0.75f * ((float)(v->vel ? v->vel : 100u) * (1.0f / 127.0f));
                float f0_hz = dt * (float)FS;
                float lfo_v = fm_sin_turns(vs->ph_sub);
                float mw_v = (float)t->mw * (1.0f / 127.0f);
                float at_v = (float)t->at * (1.0f / 127.0f);
                uint32_t ti_s = (uint32_t)(t - trk) % NTRK;
                uint32_t vi_s = (uint32_t)(v - t->v) % UL_SDSL_VPOLY;
                if (!ul_sdsl_prog[ti_s].valid)
                    ul_sdsl_load_factory(ti_s, (uint32_t)(t->preset % UL_SDSL_N_FACTORY));
                src = ul_sdsl_eval_sample(ti_s, vi_s, f0_hz, vel_v, env_v, lfo_v, mw_v, at_v, p8) * 0.85f;
                vs->ph = udsp_wrap01(ph + dt);
                break;
            }
            case UDSP_NOIS_RES:
            default: {
                rng_s = rng_s * 1664525u + 1013904223u;
                float nz = ((float)(int32_t)(rng_s >> 16) - 32768.0f) * (1.0f / 32768.0f);
                float body = fm_sin_turns(ph + 0.3f * mod01 * fm_sin_turns(ph * 2.0f));
                src = body * (0.65f - 0.35f * shape01) + nz * (0.35f + 0.55f * shape01) + sub_sig * (0.30f * sub01);
                vs->ph = udsp_wrap01(ph + dt);
                break;
            }
            }
            vs->ph_sub = udsp_wrap01(vs->ph_sub + dt * 0.5f);

            float fout;
            if (bypass) {
                fout = src * 0.78f;
            } else {
                float v3 = src - svf_s2;
                float v1 = a1_s * svf_s1 + a2_s * v3;
                float v2 = svf_s2 + a2_s * svf_s1 + a3_s * v3;
                svf_s1 = 2.0f * v1 - svf_s1;
                svf_s2 = 2.0f * v2 - svf_s2;

                float fmode = (p[P_FTYPE] == 1) ? v1 : (p[P_FTYPE] == 2 ? (src - k_svf * v1 - v2) : v2);
                float driven = fm_tanh_adaa2(fmode * (1.0f + 2.8f * drv01), &vs->adaa_drv);
                lp1 += lp_a * (driven - lp1);
                fout = lp1 * 0.85f;
            }
            os2x[sub] = fm_tanh_adaa2(fout * 1.15f, &vs->adaa_out);
        }

        /* HIIR 2x -> 1x halfband decimation + DC Blocker */
        float y_dec = dsp_hiir_2x_down(&vs->hiir, os2x[0], os2x[1]);
        float dc = y_dec - dc_x + 0.9965f * dc_y;
        dc_x = y_dec;
        dc_y = dc;

        int32_t samp = (int32_t)(fm_clampf(dc, -1.05f, 1.05f) * 36000.0f);
        out[i] += voice_amp(samp, m, i);
        if (has_stereo)
            vside[i] = voice_amp((int32_t)(fm_clampf(side_acc, -0.8f, 0.8f) * 32000.0f), m, i);
    }
    if (has_stereo)
        ul_voice_side_commit();

    vs->svf_s1 = fm_flush(svf_s1);
    vs->svf_s2 = fm_flush(svf_s2);
    vs->lp1    = fm_flush(lp1);
    vs->dc_x   = fm_flush(dc_x);
    vs->dc_y   = fm_flush(dc_y);
    vs->rng    = rng_s;
}

#if defined(FL_USERDSP_WASM) && FL_USERDSP_WASM
static uint32_t userdsp_post(track_t *t, int32_t *out, uint32_t n)
{
    uint32_t ti = (uint32_t)(t - trk);
    uint32_t i, k, h;
    const ul_user_dsp_cfg_t *uc;
    float tmp_l[CTL], tmp_r[CTL];
    int32_t *vside;
    int has_side = 0;

    if (ti >= NPART || !out || n == 0u || n > CTL)
        return 0u;
    udsp_wasm_sync_preset(ti, t);
    if (!fl_userdsp_wasm_is_loaded(ti)) {
        udsp_wasm_p_init[ti] = 0u;
        udsp_wasm_seq_mask[ti] = 0u;
        return 0u;
    }

    uc = &ul_user_dsp_cfg[ti];
    fl_userdsp_wasm_set_bypass(ti, (uc->inited && uc->bypass) ? 1 : 0);
    if (uc->inited && uc->bypass)
        return 0u;

    h = fl_userdsp_wasm_module_hash(ti);
    if (!udsp_wasm_p_init[ti] || udsp_wasm_hash_prev[ti] != h) {
        udsp_wasm_p_init[ti] = 1u;
        udsp_wasm_hash_prev[ti] = h;
        for (k = 0u; k < 8u; k++)
            udsp_wasm_p_prev[ti][k] = t->p[P_E0 + k];
    } else {
        for (k = 0u; k < 8u; k++) {
            if (t->p[P_E0 + k] != udsp_wasm_p_prev[ti][k]) {
                udsp_wasm_p_prev[ti][k] = t->p[P_E0 + k];
                fl_userdsp_wasm_set_param(ti, (int)k, (float)clamp(t->p[P_E0 + k], 0, 127) * (1.0f / 127.0f));
            }
        }
    }

    /* Emit Note Off for sequencer/arp/panel voices whose gate closed */
    if (udsp_wasm_seq_mask[ti]) {
        for (k = 0u; k < USERDSP_POLY; k++) {
            if (!((udsp_wasm_seq_mask[ti] >> k) & 1u))
                continue;
            if (udsp_wasm_seq_gate[ti][k] && (!t->v[k].active || !t->v[k].gate)) {
                udsp_wasm_seq_gate[ti][k] = 0u;
                udsp_wasm_seq_mask[ti] &= ~(1u << k);
                fl_userdsp_wasm_push_midi(ti, (uint8_t)(0x80u | (ti & 0x0Fu)), udsp_wasm_seq_note[ti][k], 0u);
            }
        }
    }

    fl_userdsp_wasm_set_sample_rate(ti, (int)FS);
    fl_userdsp_wasm_set_transport(ti, (float)clamp(song.g[G_BPM], 40, 240), song.playing ? 1 : 0, 0.0f);

    for (i = 0u; i < n; i++) {
        tmp_l[i] = 0.0f;
        tmp_r[i] = 0.0f;
    }
    if (!fl_userdsp_wasm_process(ti, tmp_l, tmp_r, n))
        return 0u;

    vside = ul_voice_side_ptr();
    for (i = 0u; i < n; i++) {
        float mf = 0.5f * (tmp_l[i] + tmp_r[i]);
        float sf = 0.5f * (tmp_r[i] - tmp_l[i]);
        out[i] += (int32_t)(mf >= 0.0f ? (mf * 32768.0f + 0.5f) : (mf * 32768.0f - 0.5f));
        if (vside) {
            int32_t ss = (int32_t)(sf >= 0.0f ? (sf * 32768.0f + 0.5f) : (sf * 32768.0f - 0.5f));
            vside[i] = ss;
            if (ss != 0)
                has_side = 1;
        }
    }
    if (has_side)
        ul_voice_side_commit();
    return 1u;
}
#endif

/* 34 Curated Presets (16 C-DSP + 6 SYNTH-DSL + 12 Faust/PlugData WASM): {ALGO, SHAPE, MOD, SUB, CUT, RES, DRIVE, TONE} */
static const preset_t USERDSP_PRESETS[34] = {
    { "SERUM FOLD", { UDSP_VA_FOLD,  68, 42, 64,  96, 36, 48,  96 }, {  2, 76, 108, 44 }, 24, 0, FX(0, 22, 24, 42), PAT(3)  },
    { "GLASS BELL", { UDSP_PM_BELL,  54, 62, 24, 112, 24, 16, 110 }, {  0, 86,  42, 72 }, 18, 0, FX(0, 28, 36, 68), PAT(7)  },
    { "HYPER SAW",  { UDSP_SUPR_WT,  84, 72, 78, 104, 32, 42, 102 }, {  4, 82, 114, 52 }, 22, 0, FX(0, 44, 28, 56), PAT(4)  },
    { "CZ RESON",   { UDSP_PHASE_PD, 76, 86, 40,  94, 48, 34,  92 }, {  0, 74,  96, 38 }, 28, 0, FX(0, 24, 20, 46), PAT(3)  },

    { "SUB REESE",  { UDSP_SUPR_WT,  78, 48, 96,  68, 42, 64,  74 }, {  2, 72, 116, 32 }, 26, 1, FX(6, 18,  0, 16), PAT(2)  },
    { "VOX PRISM",  { UDSP_FORMANT,  64, 56, 38,  98, 52, 28,  94 }, { 18, 88, 110, 64 }, 16, 0, FX(0, 32, 30, 62), PAT(5)  },
    { "ADDITIVE SILK",   { UDSP_ADD_TILT, 82, 64, 32, 108, 20, 18, 108 }, { 26, 92, 116, 76 }, 14, 0, FX(0, 36, 34, 70), PAT(5)  },
    { "CYBER RING", { UDSP_RING_FM,  72, 68, 44,  88, 56, 52,  86 }, {  0, 68,  78, 36 }, 30, 0, FX(4, 16, 26, 40), PAT(1)  },

    { "KARPLUS PING",  { UDSP_PM_BELL,  36, 48, 52,  86, 44, 24,  88 }, {  0, 72,  32, 48 }, 24, 0, FX(0, 20, 32, 54), PAT(6)  },
    { "ACID BITE",  { UDSP_VA_FOLD,  88, 28, 72,  76, 78, 74,  84 }, {  0, 64,  68, 24 }, 42, 1, FX(8,  8, 18, 22), PAT(1)  },
    { "TAPE PLUCK", { UDSP_ADD_TILT, 58, 38, 48,  84, 28, 36,  82 }, {  0, 66,  48, 42 }, 22, 0, FX(0, 26, 24, 48), PAT(6)  },
    { "WIND CHIME", { UDSP_NOIS_RES, 74, 52, 28,  92, 82, 20, 104 }, { 12, 84,  88, 72 }, 18, 0, FX(0, 30, 38, 74), PAT(7)  },

    { "PHASE PAD",  { UDSP_PHASE_PD, 52, 62, 54,  90, 30, 24,  96 }, { 34, 94, 118, 84 }, 16, 0, FX(0, 42, 34, 72), PAT(5)  },
    { "METAL HIT",  { UDSP_RING_FM,  92, 84, 36, 106, 62, 66,  98 }, {  0, 58,  24, 38 }, 28, 0, FX(4, 12, 22, 44), PAT(13) },
    { "ORGAN FORMANT", { UDSP_FORMANT,  48, 34, 62,  94, 36, 32,  90 }, {  2, 78, 112, 34 }, 14, 0, FX(0, 28, 16, 40), PAT(6)  },
    { "SHIMMER KEYS",  { UDSP_ADD_TILT, 90, 76, 46, 114, 32, 26, 114 }, {  6, 86,  96, 66 }, 20, 0, FX(0, 34, 36, 68), PAT(3)  },
    /* 6 SYNTH-DSL Live-Coding Factory Scripts (UDSP_SCRIPT = 8) */
    { "DSL ACID PIPE",   { UDSP_SCRIPT, 52, 74, 62,  96, 48, 56,  94 }, {  0, 68,  72, 28 }, 36, 1, FX(6, 10, 22, 26), PAT(1)  },
    { "DSL CHORD DRIVE", { UDSP_SCRIPT, 68, 72, 48, 104, 34, 44, 102 }, {  8, 84, 112, 56 }, 22, 0, FX(0, 32, 28, 58), PAT(3)  },
    { "DSL COMB PLUCK",  { UDSP_SCRIPT, 44, 64, 58, 108, 30, 30, 104 }, {  0, 74,  28, 48 }, 20, 0, FX(0, 24, 32, 56), PAT(6)  },
    { "DSL NOISE RES",   { UDSP_SCRIPT, 70, 66, 64,  98, 52, 42,  96 }, {  6, 80,  94, 52 }, 28, 0, FX(4, 22, 34, 64), PAT(7)  },
    { "DSL PM BELL",     { UDSP_SCRIPT, 58, 68, 42, 112, 26, 20, 112 }, {  0, 88,  34, 72 }, 18, 0, FX(0, 28, 36, 70), PAT(7)  },
    { "DSL SAW FOLD",    { UDSP_SCRIPT, 64, 70, 44, 102, 38, 40, 100 }, {  2, 78, 108, 46 }, 24, 0, FX(0, 26, 24, 48), PAT(4)  },
    /* 12 Curated Faust (8) + PlugData hvcc (4) WASM Factory Presets (UDSP_WASM = 9, v5.38) */
    { "FAUST BAMBOO WIND", { UDSP_WASM, 64, 64, 64,  96, 32, 24,  96 }, {  8, 92, 116, 64 }, 16, 0, FX(0, 18, 28, 66), PAT(5)  },
    { "FAUST BROOK",       { UDSP_WASM, 64, 64, 64,  96, 32, 24,  96 }, {  8, 92, 116, 64 }, 16, 0, FX(0, 16, 24, 62), PAT(5)  },
    { "FAUST CREAK DOOR",  { UDSP_WASM, 64, 64, 64,  96, 32, 24,  96 }, {  4, 88, 108, 48 }, 18, 0, FX(0, 14, 22, 54), PAT(12) },
    { "FAUST GLASS CHIME", { UDSP_WASM, 64, 64, 64, 108, 24, 16, 108 }, {  0, 92,  76, 72 }, 16, 0, FX(0, 24, 34, 74), PAT(7)  },
    { "PD FM BELL",        { UDSP_WASM, 64, 64, 64, 104, 28, 20, 104 }, {  0, 88,  48, 68 }, 18, 0, FX(0, 22, 30, 68), PAT(7)  },
    { "PD KARPLUS PLUCK",  { UDSP_WASM, 64, 64, 64,  96, 30, 24,  98 }, {  0, 78,  32, 48 }, 20, 0, FX(0, 18, 26, 52), PAT(3)  },
    { "PD SUB ACID",       { UDSP_WASM, 64, 64, 64,  82, 56, 48,  84 }, {  0, 72,  84, 28 }, 28, 1, FX(4, 10, 18, 28), PAT(1)  },
    { "PD WIND CHIME",     { UDSP_WASM, 64, 64, 64, 106, 24, 18, 106 }, {  0, 90,  64, 72 }, 16, 0, FX(0, 26, 34, 72), PAT(7)  },
    { "FAUST TIN RAIN",    { UDSP_WASM, 64, 64, 64,  98, 28, 22,  98 }, {  6, 92, 114, 58 }, 16, 0, FX(0, 18, 26, 62), PAT(5)  },
    { "FAUST ROOSTER",     { UDSP_WASM, 64, 64, 64,  96, 32, 24,  96 }, {  2, 86, 102, 44 }, 18, 0, FX(0, 14, 24, 54), PAT(13) },
    { "FAUST THUNDER",     { UDSP_WASM, 64, 64, 64,  88, 36, 32,  88 }, { 12, 94, 116, 76 }, 18, 0, FX(2, 22, 34, 78), PAT(5)  },
    { "FAUST WOOD KNOCK",  { UDSP_WASM, 64, 64, 64,  92, 32, 28,  92 }, {  0, 62,  16, 32 }, 20, 0, FX(0, 12, 22, 48), PAT(12) },
};

static const engine_t ENG_USERDSP = {
    .name       = "USER DSP",
    .page_title = { "USER DSP", "SHAPER" },
    .edit = {
        { "ALGO",  F_ENUM,   0, UDSP_ALGO_N - 1, 0, N_UDSP_ALGO, 0 },
        { "SHAPE", F_PCT,    0, 127,            48, 0,           0 },
        { "MOD",   F_PCT,    0, 127,            40, 0,           0 },
        { "SUB",   F_PCT,    0, 127,            64, 0,           0 },
        { "CUT",   F_CUTOFF, 0, 127,            92, 0,           0 },
        { "RES",   F_PCT,    0, 127,            28, 0,           0 },
        { "DRIVE", F_PCT,    0, 127,            36, 0,           0 },
        { "TONE",  F_PCT,    0, 127,            72, 0,           0 },
    },
    .presets  = USERDSP_PRESETS,
    .npresets = NELEM(USERDSP_PRESETS),
    .knob     = { P_E1, P_E2, P_E4, P_E5 },
    .poly     = USERDSP_POLY,
    .mem      = (uint16_t)sizeof(userdsp_mem_t),
    .keep     = 0u,
    .note_on  = userdsp_note_on,
    .render   = userdsp_render,
#if defined(FL_USERDSP_WASM) && FL_USERDSP_WASM
    .post     = userdsp_post,
#endif
};

#endif /* UNLEASHED_ENG_USERDSP_C */
