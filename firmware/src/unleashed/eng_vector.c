/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 3dSam (Clipper), Optimist contributors, Felucca Unleashed Contributors */
/* VECTOR: 4-corner float32 vector synthesis + 4-stage editable XY trajectory envelope.
 * EDIT 1 (WAVES): A, B, C, D   EDIT 2 (JOYSTICK): X, Y, MOVE, CUT */
#include "dsp_float.h"
#include "vector_tables.h"

enum { VM_OFF, VM_CIRC, VM_CIRCF, VM_EIGHT, VM_EIGHTF, VM_SWEEP, VM_SWEEPF, VM_LOOP, VM_LOOPF, VM_RND, VM_RNDF, VM_ENV4, VM_N };
static const char *const N_VMOVE[VM_N] = {"OFF", "CIRC", "CIRC+", "8", "8+", "SWEEP", "SWP+", "LOOP", "LOOP+", "RND",
                                          "RND+", "ENV4"};
static const uint16_t VEC_OFF[3] = {0, 512, 640};

typedef struct {
    float    svf_s1, svf_s2;
    float    adaa_x1, adaa_F1;
    float    prev_x01, prev_y01;
    float    cur_x01, cur_y01;
    float    env4_phase;
    float    rms_sq, agc;
    uint8_t  env4_dir;
    uint8_t  inited;
} vec_vst_t;

typedef struct {
    vec_vst_t v[NVOICE];
} vec_part_t;

ENG_MEM_FITS("VECTOR", sizeof(vec_part_t));

typedef struct {
    uint8_t  env4_en;       /* 0 = auto on VM_ENV4, 1 = always run 4-stage XY env */
    uint8_t  env4_loop;     /* 0 = ONCE, 1 = LOOP, 2 = PING-PONG */
    uint8_t  inited;
    int8_t   live_x;        /* -64..63 live telemetry X for UI diamond */
    int8_t   live_y;        /* -64..63 live telemetry Y for UI diamond */
    uint8_t  live_valid;
    int8_t   env4_x[4];     /* -64..63 stage targets */
    int8_t   env4_y[4];     /* -64..63 stage targets */
    uint16_t env4_ms[4];    /* 10..4000 ms per stage */
} vec_trk_cfg_t;

static vec_trk_cfg_t vec_trk_cfg[NTRK] __attribute__((section(".pool")));

static void vec_ensure_cfg(uint32_t ti)
{
    vec_trk_cfg_t *vc = &vec_trk_cfg[ti % NTRK];
    if (vc->inited) return;
    vc->inited    = 1u;
    vc->env4_loop = 1u;
    vc->env4_x[0] = -48; vc->env4_y[0] = -48; vc->env4_ms[0] = 220u;
    vc->env4_x[1] =  48; vc->env4_y[1] = -48; vc->env4_ms[1] = 320u;
    vc->env4_x[2] =  48; vc->env4_y[2] =  48; vc->env4_ms[2] = 420u;
    vc->env4_x[3] = -48; vc->env4_y[3] =  48; vc->env4_ms[3] = 520u;
}

static void ul_vec_set_env4(uint32_t ti, uint8_t enable, uint8_t loop_mode,
                            const int8_t x4[4], const int8_t y4[4], const uint16_t ms4[4])
{
    uint32_t k;
    vec_trk_cfg_t *vc = &vec_trk_cfg[ti % NTRK];
    vec_ensure_cfg(ti);
    vc->env4_en   = enable ? 1u : 0u;
    vc->env4_loop = (uint8_t)(loop_mode % 3u);
    for (k = 0u; k < 4u; k++) {
        if (x4)  vc->env4_x[k]  = (int8_t)clamp((int32_t)x4[k], -64, 63);
        if (y4)  vc->env4_y[k]  = (int8_t)clamp((int32_t)y4[k], -64, 63);
        if (ms4) vc->env4_ms[k] = (uint16_t)clamp((int32_t)ms4[k], 10, 4000);
    }
}

static void ul_vec_set_corners(uint32_t ti, uint8_t a, uint8_t b, uint8_t c, uint8_t d)
{
    track_t *t = &trk[ti % NTRK];
    t->p[P_E0] = (int16_t)(a % VEC_NW);
    t->p[P_E1] = (int16_t)(b % VEC_NW);
    t->p[P_E2] = (int16_t)(c % VEC_NW);
    t->p[P_E3] = (int16_t)(d % VEC_NW);
}

static inline vec_vst_t *vec_voice_state(const track_t *t, const voice_t *v)
{
    uint32_t p = (uint32_t)(t - trk);
    uint32_t vi = (uint32_t)(v - t->v);
    vec_part_t *P = (p < NPART) ? (vec_part_t *)ENG_MEM(p) : 0;
    return (P && vi < NVOICE) ? &P->v[vi] : 0;
}

static void vector_note_on(track_t *t, voice_t *v)
{
    uint32_t ti = (uint32_t)(t - trk) % NTRK;
    vec_vst_t *vs = vec_voice_state(t, v);
    vec_ensure_cfg(ti);
    v->ph[1] = 0;
    v->s[4] = v->s[5] = 0;
    v->s[6] = -1;
    if (!v->ph[2])
        v->ph[2] = 0x2545F491u ^ ((uint32_t)v->note * 2654435761u);
    if (vs) {
        if (!v->env && !v->env_out)
            memset(vs, 0, sizeof *vs);
        vs->env4_phase = 0.0f;
        vs->env4_dir   = 1u;
        vs->inited     = 0u;
        vs->rms_sq     = 0.015f;
        vs->agc        = 3.60f;
    }
}

static void vector_point_f32(const track_t *t, voice_t *v, vec_vst_t *vs, const vmod_t *m,
                             uint32_t n, float *px01, float *py01)
{
    uint32_t ti = (uint32_t)(t - trk) % NTRK;
    vec_trk_cfg_t *vc = &vec_trk_cfg[ti];
    const int16_t *p = t->p;
    uint32_t mv = (uint32_t)clamp(p[P_E6], 0, VM_N - 1);
    int fast = (mv != VM_OFF && mv != VM_ENV4 && !(mv & 1u));
    uint32_t inc = ((fast ? 6233054u : 779132u) >> CTL_LOG2) * n;
    uint32_t ph = v->ph[1];
    float x01 = ((float)clamp(p[P_E4], -64, 63) + 64.0f) * (1.0f / 127.0f)
              + (float)(m->shape - (64 << 8)) * (1.0f / 32768.0f);
    float y01 = ((float)clamp(p[P_E5], -64, 63) + 64.0f) * (1.0f / 127.0f);
    float dx = 0.0f, dy = 0.0f;
    float radius = 0.40f;

    vec_ensure_cfg(ti);
    if (mv == VM_ENV4 || vc->env4_en) {
        if (vs) {
            uint32_t st = (uint32_t)vs->env4_phase;
            if (st > 3u) st = 3u;
            uint32_t nxt = (st + 1u) & 3u;
            float frac = vs->env4_phase - (float)st;
            float ex0 = ((float)vc->env4_x[st]  + 64.0f) * (1.0f / 127.0f);
            float ey0 = ((float)vc->env4_y[st]  + 64.0f) * (1.0f / 127.0f);
            float ex1 = ((float)vc->env4_x[nxt] + 64.0f) * (1.0f / 127.0f);
            float ey1 = ((float)vc->env4_y[nxt] + 64.0f) * (1.0f / 127.0f);
            if (vc->env4_loop == 0u && vs->env4_phase >= 3.0f) {
                ex0 = ((float)vc->env4_x[3] + 64.0f) * (1.0f / 127.0f);
                ey0 = ((float)vc->env4_y[3] + 64.0f) * (1.0f / 127.0f);
                x01 = ex0 + (x01 - 0.5f) * 0.4f;
                y01 = ey0 + (y01 - 0.5f) * 0.4f;
            } else {
                float sm = frac * frac * (3.0f - 2.0f * frac);
                x01 = ex0 + sm * (ex1 - ex0) + (x01 - 0.5f) * 0.4f;
                y01 = ey0 + sm * (ey1 - ey0) + (y01 - 0.5f) * 0.4f;
            }
            float dur_s = (float)(vc->env4_ms[st] ? vc->env4_ms[st] : 200u) * 0.001f;
            float dph = ((float)n / (float)FS) / dur_s;
            if (vc->env4_loop == 2u) {
                vs->env4_phase += vs->env4_dir ? dph : -dph;
                if (vs->env4_phase >= 3.0f) { vs->env4_phase = 3.0f; vs->env4_dir = 0u; }
                else if (vs->env4_phase <= 0.0f) { vs->env4_phase = 0.0f; vs->env4_dir = 1u; }
            } else if (vc->env4_loop == 1u) {
                vs->env4_phase += dph;
                if (vs->env4_phase >= 4.0f) vs->env4_phase -= 4.0f;
            } else {
                vs->env4_phase += dph;
                if (vs->env4_phase > 3.0f) vs->env4_phase = 3.0f;
            }
        }
    } else {
        float t = (float)ph * (1.0f / 4294967296.0f);
        switch (mv) {
        case VM_CIRC: case VM_CIRCF:
            dx = fm_sin_turns(t + 0.25f) * radius;
            dy = fm_sin_turns(t) * radius;
            break;
        case VM_EIGHT: case VM_EIGHTF:
            dx = fm_sin_turns(t) * radius;
            dy = fm_sin_turns(t * 2.0f) * (radius * 0.75f);
            break;
        case VM_SWEEP: case VM_SWEEPF: {
            float q = t;
            float e = 1.0f - (1.0f - q) * (1.0f - q);
            x01 = fm_clampf(x01, 0.0f, 1.0f) * e;
            y01 = fm_clampf(y01, 0.0f, 1.0f) * e;
            if (ph + inc < ph) inc = 0xFFFFFFFFu - ph;
            break;
        }
        case VM_LOOP: case VM_LOOPF: {
            uint32_t side = ph >> 30;
            float f = ((float)((ph >> 15) & 0x7FFFu) * (1.0f / 16384.0f)) - 1.0f;
            dx = (side == 0u ? f : side == 1u ? 1.0f : side == 2u ? -f : -1.0f) * 0.5f;
            dy = (side == 0u ? -1.0f : side == 1u ? f : side == 2u ? 1.0f : -f) * 0.5f;
            break;
        }
        case VM_RND: case VM_RNDF: {
            if (ph + inc < ph || v->s[6] < 0) {
                uint32_t rx_n = v->ph[2] = v->ph[2] * 1664525u + 1013904223u;
                uint32_t ry_n = v->ph[2] = v->ph[2] * 1664525u + 1013904223u;
                v->s[5] = (int32_t)((ry_n & 0xFFFF0000u) | ((rx_n >> 16) & 0xFFFFu));
            }
            float tx = ((float)(int16_t)(v->s[5] & 0xFFFF) * (1.0f / 32768.0f)) * radius;
            float ty = ((float)(int16_t)(v->s[5] >> 16) * (1.0f / 32768.0f)) * radius;
            float rx = (float)(int16_t)(v->s[4] & 0xFFFF) * (1.0f / 32768.0f);
            float ry = (float)(int16_t)(v->s[4] >> 16) * (1.0f / 32768.0f);
            float k  = fast ? 0.25f : 0.03125f;
            rx += (tx - rx) * k;
            ry += (ty - ry) * k;
            v->s[4] = (int32_t)(((uint32_t)(uint16_t)(int16_t)(rx * 32767.0f)) |
                                ((uint32_t)(uint16_t)(int16_t)(ry * 32767.0f) << 16));
            dx = rx;
            dy = ry;
            break;
        }
        default:
            break;
        }
        v->ph[1] = ph + inc;
    }

    float ox = fm_clampf(x01 + dx, 0.0f, 1.0f);
    float oy = fm_clampf(y01 + dy, 0.0f, 1.0f);
    *px01 = ox;
    *py01 = oy;
    vc->live_x = (int8_t)clamp((int32_t)(ox * 127.0f - 64.0f + 0.5f), -64, 63);
    vc->live_y = (int8_t)clamp((int32_t)(oy * 127.0f - 64.0f + 0.5f), -64, 63);
    vc->live_valid = 1u;
}

static inline float vec_sample_f32(const int16_t *wt, uint32_t ph, uint32_t sh, uint32_t mask)
{
    uint32_t k  = ph >> sh;
    uint32_t k0 = (k - 1u) & mask;
    uint32_t k2 = (k + 1u) & mask;
    uint32_t k3 = (k + 2u) & mask;
    float fr = (float)(ph & ((1u << sh) - 1u)) * (1.0f / (float)(1u << sh));
    float y0 = (float)wt[k0] * (1.0f / 32768.0f);
    float y1 = (float)wt[k]  * (1.0f / 32768.0f);
    float y2 = (float)wt[k2] * (1.0f / 32768.0f);
    float y3 = (float)wt[k3] * (1.0f / 32768.0f);
    float c0 = y1;
    float c1 = 0.5f * (y2 - y0);
    float c2 = y0 - 2.5f * y1 + 2.0f * y2 - 0.5f * y3;
    float c3 = 0.5f * (y3 - y0) + 1.5f * (y1 - y2);
    return ((c3 * fr + c2) * fr + c1) * fr + c0;
}

static void vector_render(track_t *t, voice_t *v, int32_t *out, uint32_t n, const vmod_t *m)
{
    const int16_t *p = t->p;
    uint32_t i, ph = v->ph[0], inc = m->inc;
    uint32_t lv = inc < 20270000u ? 0u : inc < 81100000u ? 1u : 2u;
    uint32_t sh = 23u + 2u * lv, mask = (512u >> (2u * lv)) - 1u;
    const int16_t *wa = VEC_WAVE[(uint32_t)clamp(p[P_E0], 0, VEC_NW - 1)] + VEC_OFF[lv];
    const int16_t *wb = VEC_WAVE[(uint32_t)clamp(p[P_E1], 0, VEC_NW - 1)] + VEC_OFF[lv];
    const int16_t *wc = VEC_WAVE[(uint32_t)clamp(p[P_E2], 0, VEC_NW - 1)] + VEC_OFF[lv];
    const int16_t *wd = VEC_WAVE[(uint32_t)clamp(p[P_E3], 0, VEC_NW - 1)] + VEC_OFF[lv];
    vec_vst_t *vs = vec_voice_state(t, v);
    float x1, y1, x0, y0;
    if (n == 0 || n > CTL)
        return;

    vector_point_f32(t, v, vs, m, n, &x1, &y1);
    if (vs && vs->inited) {
        x0 = vs->prev_x01;
        y0 = vs->prev_y01;
    } else {
        x0 = x1;
        y0 = y1;
        if (vs) vs->inited = 1u;
    }
    if (vs) {
        vs->prev_x01 = x1;
        vs->prev_y01 = y1;
        vs->cur_x01  = x1;
        vs->cur_y01  = y1;
    }
    v->s[6] = 1;

    float a0 = (1.0f - x0) * (1.0f - y0), b0 = x0 * (1.0f - y0), c0 = (1.0f - x0) * y0, d0 = x0 * y0;
    float a1 = (1.0f - x1) * (1.0f - y1), b1 = x1 * (1.0f - y1), c1 = (1.0f - x1) * y1, d1 = x1 * y1;
    float inv_n = 1.0f / (float)n;
    float da = (a1 - a0) * inv_n, db = (b1 - b0) * inv_n, dc = (c1 - c0) * inv_n, dd = (d1 - d0) * inv_n;

    /* Clean float32 ZDF SVF filter */
    float cut_p = fm_clampf((float)p[P_E7] + (float)m->cutoff * (1.0f / 256.0f)
                            + (float)(v->pitch16 - 60 * 16) * (1.0f / 32.0f), 0.0f, 127.0f);
    float fc_hz = 40.0f * fm_exp2f(cut_p * (8.9f / 127.0f));
    if (fc_hz > (float)FS * 0.42f) fc_hz = (float)FS * 0.42f;
    float g_svf  = fm_tanf(FM_PI * fc_hz / (float)FS);
    float k_svf  = 1.62f;
    float a1_svf = 1.0f / (1.0f + g_svf * (g_svf + k_svf));
    float a2_svf = g_svf * a1_svf;
    float a3_svf = g_svf * a2_svf;

    float svf_s1 = vs ? vs->svf_s1 : 0.0f;
    float svf_s2 = vs ? vs->svf_s2 : 0.0f;
    float adaa_x1 = vs ? vs->adaa_x1 : 0.0f;
    float adaa_F1 = vs ? vs->adaa_F1 : 0.0f;
    float rms_est = fm_sqrtf((vs ? vs->rms_sq : 0.015f) + 1e-6f);
    float agc_tgt = fm_clampf(0.67f / (rms_est > 0.025f ? rms_est : 0.025f), 0.50f, 8.20f);
    float agc = (vs && vs->agc > 0.1f) ? vs->agc : 3.60f;
    float dagc = (agc_tgt - agc) * inv_n;
    float blk_sq = 0.0f;

    for (i = 0; i < n; i++, ph += inc) {
        float sa = vec_sample_f32(wa, ph, sh, mask);
        float sb = vec_sample_f32(wb, ph, sh, mask);
        float sc = vec_sample_f32(wc, ph, sh, mask);
        float sd = vec_sample_f32(wd, ph, sh, mask);
        float mix = sa * a0 + sb * b0 + sc * c0 + sd * d0;
        a0 += da; b0 += db; c0 += dc; d0 += dd;

        float v3 = mix - svf_s2;
        float v1 = a1_svf * svf_s1 + a2_svf * v3;
        float v2 = svf_s2 + a2_svf * svf_s1 + a3_svf * v3;
        svf_s1 = fm_clampf(2.0f * v1 - svf_s1, -2.5f, 2.5f);
        svf_s2 = fm_clampf(2.0f * v2 - svf_s2, -2.5f, 2.5f);

        blk_sq += v2 * v2;
        float yo = fm_tanh_adaa1(v2 * agc, &adaa_x1, &adaa_F1);
        agc += dagc;
        int32_t samp = (int32_t)(fm_clampf(yo, -0.95f, 0.95f) * 12700.0f);
        out[i] += VOICE_OUT(samp, amp_at(m, i), 1);
    }
    v->ph[0] = ph;
    if (vs) {
        float blk_ms = blk_sq * inv_n;
        if (!(blk_ms >= 0.0f && blk_ms <= 16.0f)) blk_ms = 0.03f;
        vs->rms_sq = fm_flush(vs->rms_sq + 0.22f * (blk_ms - vs->rms_sq));
        vs->agc = fm_clampf(agc, 0.50f, 8.20f);
        vs->svf_s1 = fm_flush(svf_s1);
        vs->svf_s2 = fm_flush(svf_s2);
        vs->adaa_x1 = adaa_x1;
        vs->adaa_F1 = adaa_F1;
    }
}

static const preset_t VECTOR_PRESETS[] = {
    /* {A, B, C, D, X, Y, MOVE, CUT}, {A D S R}, fenv, mono */
    {"VECTOR SYNTH PAD",       { 2,  7, 14,  9,   0,   0, VM_CIRC,   100}, { 70, 100, 115,  95},  0, 0, FX( 0, 30, 20, 60), PAT(5)},
    {"VECTOR SWEEP", { 0, 11, 13, 12,  30,  30, VM_SWEEP,  110}, { 40, 100, 115,  90},  0, 0, FX( 0, 20, 30, 50), PAT(5)},
    {"VECTOR BRASS",     {11,  2,  3, 12, -40, -20, VM_OFF,     84}, { 16,  84, 100,  50}, 30, 0, FX( 0,  0, 10, 30), PAT(6)},
    {"VECTOR GLASS",     { 9, 15,  0,  6, -20,  10, VM_EIGHT,  118}, { 10, 100,  90,  80},  0, 0, FX( 0, 40, 30, 60), PAT(6)},
    {"VOX MORPH",    { 7,  8, 10,  1,   0, -10, VM_LOOP,   104}, { 50, 100, 115,  90},  0, 0, FX( 0, 30, 20, 60), PAT(5)},
    {"DIGITAL BELLS",   {13,  9, 15,  0,  20,  20, VM_RND,    120}, {  0,  96,  50,  80},  0, 0, FX( 0, 30, 40, 60), PAT(7)},
    {"VECTOR BASS",      { 2,  3,  4,  0, -50, -50, VM_SWEEPF,  70}, {  0,  76, 100,  24}, 30, 1, FX(10,  0,  0, 10), PAT(2)},
    {"WAVE LOOP",    { 3, 13, 12,  5,   0,   0, VM_LOOPF,  108}, { 10,  90, 110,  60},  0, 0, FX( 0, 20, 40, 40), PAT(4)},
    {"ORGAN DRIFT",  { 6, 10,  1,  0, -30,  20, VM_RND,    112}, {  6,  60, 127,  40},  0, 0, FX( 0, 20,  0, 40), PAT(6)},
    {"VECTOR STRINGS",    {14,  2,  7, 10,  10, -10, VM_CIRC,    96}, { 80, 100, 120, 100},  0, 0, FX( 0, 40, 20, 70), PAT(5)},
    {"METAL HIT",    {15,  9, 13, 12,  40, -30, VM_SWEEPF, 120}, {  0,  80,  42,  70},  0, 0, FX( 0, 20, 30, 60), PAT(7)},
    {"HOLLOW KEYS",  {10,  1,  6,  4, -20, -20, VM_OFF,     98}, {  0,  88,  60,  60}, 20, 0, FX( 0, 20, 20, 40), PAT(6)},
    {"RESONANT VECTOR",  {12,  2,  5, 11,   0,   0, VM_EIGHTF, 100}, {  0,  90, 110,  50}, 10, 0, FX( 0,  0, 30, 40), PAT(4)},
    {"SPACE DRONE",  { 9, 13,  7, 15,   0,   0, VM_RND,    110}, {110, 100, 127, 110},  0, 0, FX( 0, 34, 20, 54), PAT(5)},
    {"VECTOR LEAD",      { 2, 11,  4, 12, -10, -40, VM_CIRCF,  104}, {  0,  80, 110,  40}, 10, 1, FX(10,  0, 30, 30), PAT(4)},
    {"VECTOR CHOIR",     { 7,  8,  0, 10,   0,  20, VM_ENV4,    76}, { 90, 100,  76, 100},  0, 0, FX( 0,  8,  6, 16), PAT(5)},
#ifdef STALLION_BANK_VECTOR
    STALLION_BANK_VECTOR
#endif
};

static const engine_t ENG_VECTOR = {
    .name = "VECTOR",
    .page_title = {"WAVES", "JOYSTICK"},
    .edit = {
        PN("A",    F_ENUM,   0, VEC_NW - 1, 2, N_VEC_WAVE),
        PN("B",    F_ENUM,   0, VEC_NW - 1, 7, N_VEC_WAVE),
        PN("C",    F_ENUM,   0, VEC_NW - 1, 14, N_VEC_WAVE),
        PN("D",    F_ENUM,   0, VEC_NW - 1, 9, N_VEC_WAVE),
        PU("X",    F_BIPCT,-64, 63,         0, 0),
        PU("Y",    F_BIPCT,-64, 63,         0, 0),
        PN("MOVE", F_ENUM,   0, VM_N - 1,   VM_CIRC, N_VMOVE),
        PU("CUT",  F_CUTOFF, 0, 127,      100, 0),
    },
    .presets = VECTOR_PRESETS,
    .npresets = NELEM(VECTOR_PRESETS),
    .knob = {P_E4, P_E5, P_E7, P_E6},
    .keep = 0x03,
    .note_on = vector_note_on,
    .render = vector_render,
    .mem = (uint16_t)sizeof(vec_part_t),
};
