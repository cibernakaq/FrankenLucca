/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 Kerem Kilic (Ellic Studio)
 * Adapted for Felucca Unleashed (16-voice shared pool, 2x oversampling, Felucca engine_t). */
/* P5 REV4: full Prophet-5 Rev 4 synthesizer ported from Saadet (eng_prophet_test.c).
 * Features:
 *   - Dual oscillators A/B with polyBLEP saw/pulse, Osc B triangle, Fine B, Hard Sync with
 *     two-sample BLEP correction, Osc B Lo-Freq (7-octave drop) and Key-Track off, Noise.
 *   - Full Poly-Mod: Filter Env + Osc B -> Osc A Freq, Osc A PW, Filter Cutoff.
 *   - Dual filter characters: Rev 1/2 SSI (per-stage tanh saturation) and Rev 3/4 Curtis.
 *   - 2x internal oversampling (P5S_OVERSAMPLE = 2) for clean high-resonance & hard sync.
 *   - VINTAGE (0..127) per-voice pitch, cutoff, amplitude, and envelope mismatch drift.
 *   - Dual dedicated envelopes (Filter with optional SSM linear decay + Amp, velocity toggles).
 *   - Shared multi-waveform LFO + Noise Wheel Mix with MW and Aftertouch modulation.
 *   - Thermal self-oscillation seeding when mixers are closed and resonance >= 110.
 *   - Per-voice 5 Hz DC coupling capacitor.
 *
 * EDIT 1 (FILTER/TUNE): CUT, RES, TUNA, TUNB   EDIT 2 (PW/MIX): PWA, PWB, MIXA, MIXB
 * Deep-edit pages (FAM_EDIT, P5 REV4 only): P5 OSC, P5 FLT, P5 ENV, P5 MOD (ui_p5.c). */
#ifndef P5S_OVERSAMPLE
#define P5S_OVERSAMPLE 2u
#endif
#define P5S_POLY 16u

#include "p5_tables_saadet.h"
#include "p5_patch.h"
#include "p5_presets.h"

static inline float p5s_flush(float x) { return fm_fabsf(x) < 1e-20f ? 0.0f : x; }

#ifdef P5S_LOCAL_FACTORY_H
#include P5S_LOCAL_FACTORY_H
#endif

typedef struct {
    float value;
    uint8_t stage;
} p5s_env_t;

typedef struct {
    uint32_t phase[2];
    float z[4], triangle, sync_tail;
    float adaa_x1, adaa_F1;
    int32_t noise;
    int32_t drift, filter_drift, amp_drift, env_drift;
    float filter_prev, amp_prev;
    float poly_gain_prev, onset_gain;
    int32_t glide_pitch, last_pcm;
    float coupling;
    int32_t vel_amp;
    float coeff_cut, coeff_k, coeff_g[4], coeff_inv;
    uint32_t coeff_valid;
#if !defined(__PI32V2__)
    dsp_hiir_2x_t hiir;
#endif
    p5s_env_t filter, amp;
} p5s_voice_t;

typedef struct {
    float f0, a0, f1, a1, cut, k, filter_gain, filter_velocity, poly0, poly1, env_amount;
    float pa_env, pa_b, pf_env, pf_b, pw_env, pw_b, pwm_a, pwm_b, la, lb, ln;
    uint32_t ia, ib;
    const float *wheel, *wheel_pitch;
} p5s_render_params_t;

typedef struct {
    p5s_voice_t voice[P5S_POLY];
    uint32_t lfo;
    int32_t lfo_value, last_pitch, mod_noise;
    float wheel[CTL * P5S_OVERSAMPLE], wheel_pitch[CTL * P5S_OVERSAMPLE];
    uint8_t value[56], input_key[56], base_valid;
    int16_t base_e[8];
    int32_t coarse_a, coarse_b, fixed_b, fine_b;
    p5s_render_params_t base;
} p5s_part_t;

ENG_MEM_FITS("P5 REV4", sizeof(p5s_part_t));

static p5s_patch_t p5s_patch[NPART] __attribute__((section(".pool")));
static uint8_t p5s_ready[NPART];

static inline p5s_part_t *p5s_part(uint32_t part) { return (p5s_part_t *)ENG_MEM(part % NPART); }

static const p5s_recipe_t P5F_RECIPES[] = {
    /* Folded standout PROPHET presets into REV-5 */
    {"PROPHET BRASS CL",  24,24, 12, 1,0, 1,0,0, 64,64, 0,0,1,  0,
                    112,110, 0, 52, 20, 1, 1, 74, 1, 0, 22,
                     14,70, 96,40, 14,70, 96,40, 1,
                      0, 0, 0,0,0,
                     52, 0, 0,1,0,  0, 1,1,0,0,0, 1,0,
                      0, 5, 0, 1, 0,   0,20,10,30, 6},
    {"PROPHET SYNC SWEEP",  24,31,  4, 1,1, 0,1,0, 64,64, 1,0,1, 12,
                    118, 0,  0, 96, 22, 1, 1, 44, 0, 0, 16,
                      0,90, 80,50,  0,90, 80,50, 1,
                     30, 0, 1,0,0,
                     56, 0, 0,1,0,  0, 1,0,0,0,0, 0,0,
                      1, 4, 2, 1, 0,   0, 0,30,30, 4},
    {"PROPHET PMOD BELL",  24,43,  0, 1,0, 0,1,0, 64,64, 0,0,1,  0,
                    120, 0,  0,100, 12, 1, 1,  0, 0, 0, 14,
                      0,90,  0,80,  0,90,  0,80, 1,
                     40, 0, 1,0,0,
                     48, 0, 0,1,0,  0, 1,0,0,0,0, 0,0,
                      0, 5, 0, 1, 0,   0,10,30,60, 7},
    {"PROPHET WAH SWEEP",   24,24,  8, 0,1, 1,0,0, 40,64, 0,0,1,  0,
                    104,96,  0, 34, 88, 1, 0, 82, 1, 0, 32,
                     10,80, 90,50, 10,80, 90,50, 1,
                      0,36, 0,0,1,
                     50, 0, 0,1,0,  0, 0,0,0,0,1, 1,0,
                      0, 5, 0, 1, 0,   0,20,30,40, 4},
    {"OBERHEIM PROPHET",    24,31, 10, 0,1, 0,1,0, 38,64, 0,0,1,  0,
                    108,108, 0, 92, 34, 0, 0, 62, 1, 0, 40,
                     28,92,116,68, 28,92,116,68, 1,
                     10, 0, 0,1,0,
                     46, 0, 0,1,0, 16, 1,1,0,0,0, 0,0,
                      0, 5, 2, 1, 0,   0,36,28,58, 5},
    {"PROPHET TIDES PAD",   24,36,  8, 1,1, 0,1,0, 46,64, 1,0,1,  0,
                    104,112, 0, 78, 42, 1, 1, 68, 1, 0, 26,
                      4,80,102,52,  4,80,102,52, 1,
                     22, 0, 1,0,1,
                     58, 0, 0,1,0, 12, 1,0,0,0,1, 0,0,
                      0, 5, 0, 1, 0,   4,24,26,48, 3},
    {"ARENA ROCK POLY",     24,26, 10, 0,1, 0,1,0, 42,64, 0,0,1,  0,
                    108,104, 0, 88, 36, 0, 0, 68, 1, 0, 38,
                      2,78,108,42,  2,78,108,42, 1,
                      8, 0, 0,1,0,
                     48, 0, 0,1,0, 12, 1,1,0,0,0, 0,0,
                      0, 5, 2, 1, 0,   6,32,26,48, 6},
};

static void p5s_recipe_build_ex(uint32_t pi, p5s_patch_t *out)
{
    uint32_t total = (uint32_t)(P5S_NRECIPES + NELEM(P5F_RECIPES));
    uint32_t idx = pi % total;
    if (idx < 32u) {
        p5s_recipe_build(idx, out);
    } else if (idx < 32u + (uint32_t)NELEM(P5F_RECIPES)) {
        const p5s_recipe_t *r = &P5F_RECIPES[idx - 32u];
        /* Build patch using same recipe field layout as p5s_recipe_build */
        uint32_t nlen = 0;
        memset(out, 0, sizeof *out);
        out->raw[P5S_FREQ_A] = r->fa; out->raw[P5S_FREQ_B] = r->fb; out->raw[P5S_FINE_B] = r->fine_b;
        out->raw[P5S_SAW_A] = r->sa; out->raw[P5S_PULSE_A] = r->pa;
        out->raw[P5S_SAW_B] = r->sb; out->raw[P5S_TRI_B] = r->tb; out->raw[P5S_PULSE_B] = r->pb;
        out->raw[P5S_PW_A] = r->pwa; out->raw[P5S_PW_B] = r->pwb;
        out->raw[P5S_SYNC] = r->sync; out->raw[P5S_LOW_B] = r->low_b; out->raw[P5S_KEY_B] = r->key_b;
        out->raw[P5S_GLIDE] = r->glide;
        out->raw[P5S_LEVEL_A] = r->la; out->raw[P5S_LEVEL_B] = r->lb; out->raw[P5S_NOISE] = r->noise;
        out->raw[P5S_CUTOFF] = r->cut; out->raw[P5S_RESONANCE] = r->res; out->raw[P5S_KEY_FILTER] = r->kflt;
        out->raw[P5S_FILTER_REV] = r->rev; out->raw[P5S_ENV_FILTER] = r->eflt;
        out->raw[P5S_VEL_FILTER] = r->vflt; out->raw[P5S_VEL_AMP] = r->vamp; out->raw[P5S_VINTAGE] = r->vintage;
        out->raw[P5S_ATTACK_FILTER] = r->f_atk; out->raw[P5S_DECAY_FILTER] = r->f_dec;
        out->raw[P5S_SUSTAIN_FILTER] = r->f_sus; out->raw[P5S_RELEASE_FILTER] = r->f_rel;
        out->raw[P5S_ATTACK_AMP] = r->a_atk; out->raw[P5S_DECAY_AMP] = r->a_dec;
        out->raw[P5S_SUSTAIN_AMP] = r->a_sus; out->raw[P5S_RELEASE_AMP] = r->a_rel;
        out->raw[P5S_RELEASE_ON] = r->rel_on;
        out->raw[P5S_POLY_ENV] = r->pm_env; out->raw[P5S_POLY_B] = r->pm_b;
        out->raw[P5S_POLY_FREQ] = r->pm_freq; out->raw[P5S_POLY_PW] = r->pm_pw; out->raw[P5S_POLY_FILTER] = r->pm_flt;
        out->raw[P5S_LFO_RATE] = r->lrate; out->raw[P5S_LFO_INITIAL] = r->linit;
        out->raw[P5S_LFO_SAW] = r->lsaw; out->raw[P5S_LFO_TRI] = r->ltri; out->raw[P5S_LFO_PULSE] = r->lpul;
        out->raw[P5S_WHEEL_MIX] = r->wmix; out->raw[P5S_WHEEL_FREQ_A] = r->wfa; out->raw[P5S_WHEEL_FREQ_B] = r->wfb;
        out->raw[P5S_WHEEL_PW_A] = r->wpwa; out->raw[P5S_WHEEL_PW_B] = r->wpwb; out->raw[P5S_WHEEL_FILTER] = r->wflt;
        out->raw[P5S_PRESS_FILTER] = r->atf; out->raw[P5S_PRESS_LFO] = r->atl;
        out->raw[P5S_UNISON] = r->uni; out->raw[P5S_UNISON_COUNT] = r->ucnt; out->raw[P5S_UNISON_DETUNE] = r->udtn;
        out->raw[P5S_BEND] = r->bend; out->raw[P5S_RETRIGGER] = r->retrig;
        memset(out->raw + P5S_NAME, ' ', P5S_NAME_LEN);
        while (r->name[nlen] && nlen < P5S_NAME_LEN) {
            out->raw[P5S_NAME + nlen] = (uint8_t)r->name[nlen];
            nlen++;
        }
    } else {
        p5s_recipe_build(idx - (uint32_t)NELEM(P5F_RECIPES), out);
    }
}

static p5s_patch_t *p5s_patch_of(const track_t *t)
{
    uint32_t k = (uint32_t)(t - trk) % NPART;
    if (!p5s_ready[k]) {
        p5s_recipe_build_ex(t->preset, &p5s_patch[k]);
        p5s_ready[k] = 1;
    }
    return &p5s_patch[k];
}

static inline p5s_voice_t *p5s_voice(const track_t *t, const voice_t *v)
{
    return &p5s_part((uint32_t)(t - trk))->voice[(uint32_t)(v - t->v) % P5S_POLY];
}

static void p5s_invalidate(uint32_t tr)
{
    tr %= NPART;
    if (eng_mem_owner[tr] == ENGI_P5 + 1u)
        p5s_part(tr)->base_valid = 0;
}

/* Native performance controls apply to Felucca's track allocator on preset/SysEx load or edit. */
static void p5s_track_accept(track_t *t)
{
    const uint8_t *p = p5s_patch_of(t)->raw;
    t->p[P_VOICE] = p[P5S_UNISON] ? V_UNISON : V_POLY;
    t->p[P_PRIO] = p[P5S_RETRIGGER] < 2u ? 1 : 0;
    t->p[P_DETUNE] = (int16_t)(clamp(p[P5S_UNISON_DETUNE], 0, 7) * 127 / 7);
    t->p[P_ALLOC] = 1;
}

static inline int32_t p5s_val(const uint8_t *p, uint32_t k);

static void p5s_sync_e_from_patch(track_t *t)
{
    const uint8_t *r = p5s_patch_of(t)->raw;
    t->p[P_E0] = (int16_t)p5s_val(r, P5S_CUTOFF);
    t->p[P_E1] = (int16_t)p5s_val(r, P5S_RESONANCE);
    t->p[P_E2] = (int16_t)(clamp((int32_t)p5s_val(r, P5S_FREQ_A), 0, 96) / 2 - 12);
    t->p[P_E3] = r[P5S_KEY_B]
        ? (int16_t)(clamp((int32_t)p5s_val(r, P5S_FREQ_B), 0, 96) / 2 - 12)
        : (int16_t)(clamp((int32_t)p5s_val(r, P5S_FREQ_B), 0, 127) * 48 / 127 - 12);
    t->p[P_E4] = (int16_t)p5s_val(r, P5S_PW_A);
    t->p[P_E5] = (int16_t)p5s_val(r, P5S_PW_B);
    t->p[P_E6] = (int16_t)p5s_val(r, P5S_LEVEL_A);
    t->p[P_E7] = (int16_t)p5s_val(r, P5S_LEVEL_B);
    t->p[P_ATK] = (int16_t)p5s_val(r, P5S_ATTACK_AMP);
    t->p[P_DEC] = (int16_t)p5s_val(r, P5S_DECAY_AMP);
    t->p[P_SUS] = (int16_t)p5s_val(r, P5S_SUSTAIN_AMP);
    t->p[P_REL] = (int16_t)p5s_val(r, P5S_RELEASE_AMP);
}

static void p5s_load_preset(uint32_t tr, uint32_t pi)
{
    tr %= NPART;
    p5s_recipe_build_ex(pi, &p5s_patch[tr]);
    p5s_ready[tr] = 1;
    p5s_invalidate(tr);
    p5s_track_accept(&trk[tr]);
    p5s_sync_e_from_patch(&trk[tr]);
}

static inline float p5s_blep(uint32_t ph, uint32_t inc)
{
    if (!inc)
        return 0.0f;
    if (ph < inc) {
        float x = (float)ph / (float)inc;
        return x + x - x * x - 1.0f;
    }
    if (ph > 0xFFFFFFFFu - inc) {
        float x = -(float)(0xFFFFFFFFu - ph) / (float)inc;
        return x * x + x + x + 1.0f;
    }
    return 0.0f;
}

static inline float p5s_osc_saw(uint32_t ph, uint32_t inc)
{
    return (float)ph * (1.0f / 2147483648.0f) - 1.0f - p5s_blep(ph, inc);
}

static inline float p5s_softclip(float x)
{
    float a = fm_fabsf(x) * 128.0f;
    uint32_t i;
    float y;
    if (a >= 1024.0f)
        return x < 0.0f ? -1.0f : 1.0f;
    i = (uint32_t)a;
    y = P5S_TANH[i] + (P5S_TANH[i + 1u] - P5S_TANH[i]) * (a - (float)i);
    return x < 0.0f ? -y : y;
}

static inline int32_t p5s_val(const uint8_t *p, uint32_t k) { return p[k] > 127u ? 127 : (int32_t)p[k]; }
#define P5S_ENV_FADE_START (1.0f / 512.0f)              /* ~-54 dB: begin smooth linear tail taper */
#define P5S_ENV_FADE_STEP  (P5S_ENV_FADE_START / 64.0f) /* ~46 ms zero-click landing to exact 0.0f */

static float p5s_env_tick(p5s_env_t *e, int gate, const uint8_t *p,
                          uint32_t a, uint32_t d, uint32_t s, uint32_t r,
                          int32_t variation, const uint8_t *value, int ssm, int is_amp)
{
    float target = (float)value[s] * (1.0f / 127.0f);
    float scale = 1.0f + (float)variation * (1.0f / 32768.0f);
    uint32_t rel = p[P5S_RELEASE_ON] ? value[r] : 16u;
    if (!gate && e->stage != 0u)
        e->stage = 3;
    if (e->stage == 1u) {
        float atk_step = P5S_ENV_ATK[value[a]] * scale;
        float atk_cap = is_amp ? 0.16f : 0.22f; /* >= ~4.5 ms amp / ~3.3 ms filter de-click floor */
        if (atk_step > atk_cap)
            atk_step = atk_cap;
        e->value += atk_step;
        if (e->value >= 1.0f) {
            e->value = 1.0f;
            e->stage = 2;
        }
    } else if (e->stage == 3u && e->value <= P5S_ENV_FADE_START) {
        float fstep = (rel < 40u) ? (P5S_ENV_FADE_START / 8.0f) : P5S_ENV_FADE_STEP;
        e->value -= fstep;
        if (e->value <= 0.0f) {
            e->value = 0.0f;
            e->stage = 0;
        }
    } else if (ssm && e->stage >= 2u) {
        float step = P5S_ENV_SSM[e->stage == 2u ? value[d] : rel] * scale;
        if (e->stage == 3u)
            target = 0.0f;
        e->value += fm_clampf(target - e->value, -step, step);
    } else if (e->stage == 2u) {
        e->value += (target - e->value) * fm_minf(P5S_ENV_EXP[value[d]] * scale, 1.0f);
    } else if (e->stage == 3u) {
        e->value -= e->value * fm_minf(P5S_ENV_EXP[rel] * scale, 1.0f);
    }
    return e->value;
}

static void p5s_note_on(track_t *t, voice_t *v)
{
    p5s_voice_t *s = p5s_voice(t, v);
    p5s_part_t *part = p5s_part((uint32_t)(t - trk));
    const uint8_t *p = p5s_patch_of(t)->raw;
    int sounding = (v->env != 0 || v->env_out != 0);
    int32_t vintage;
    if (!sounding) {
        memset(s, 0, sizeof *s);
        s->phase[0] = v->ph[0];
        s->phase[1] = v->ph[1];
        s->triangle = 1.0f;
#if !defined(__PI32V2__)
        dsp_hiir_2x_init(&s->hiir);
#endif
        /* Thermal excitation seeds filter self-oscillation when mixer is shut */
        if (p[P5S_RESONANCE] >= 110u && !p[P5S_LEVEL_A] && !p[P5S_LEVEL_B] && !p[P5S_NOISE]) {
            s->z[0] = 0.05f;
            s->z[2] = -0.05f;
        }
        s->poly_gain_prev = 1.0f;
        s->onset_gain = 0.0f;
        s->noise = (int32_t)(0x5A1793u + v->age * 17u + (uint32_t)(v - t->v) * 101u);
        s->vel_amp = p[P5S_VEL_AMP] ? (int32_t)v->mvel * 258 : 32767;
        s->glide_pitch = part->last_pitch ? part->last_pitch : v->pitch16;
    }
    part->last_pitch = v->pitch16;
    s->filter.stage = s->amp.stage = 1;
    vintage = p5s_val(p, P5S_VINTAGE);
    s->drift = ((int32_t)(noise32(&s->noise) & 255u) - 128) * vintage / 1024;
    s->filter_drift = ((int32_t)(noise32(&s->noise) & 255u) - 128) * vintage / 32;
    s->amp_drift = ((int32_t)(noise32(&s->noise) & 255u) - 128) * vintage / 16;
    s->env_drift = ((int32_t)(noise32(&s->noise) & 255u) - 128) * vintage / 128;
    if (!sounding && p[P5S_LOW_B])
        s->phase[1] = noise32(&s->noise);
}

static int p5s_done(track_t *t, voice_t *v)
{
    p5s_voice_t *s = p5s_voice(t, v);
    return !v->gate && s->amp.stage == 0u && s->amp_prev <= 0.0f;
}

static inline float p5s_lfo_wave(uint32_t phase, const uint8_t *p)
{
    float pos = (float)phase * (1.0f / 4294967296.0f), y = 0.0f;
    uint32_t n = 0;
    if (p[P5S_LFO_SAW]) {
        y += pos;
        n++;
    }
    if (p[P5S_LFO_TRI]) {
        y += phase < 0x80000000u ? pos * 2.0f - 0.5f : 1.5f - pos * 2.0f;
        n++;
    }
    if (p[P5S_LFO_PULSE]) {
        y += phase < 0x80000000u ? 1.0f : 0.0f;
        n++;
    }
    return n == 1u ? y : n == 2u ? y * 0.5f : n == 3u ? y / 3.0f : 0.0f;
}

static inline float p5s_pitch_ratio(float x)
{
    int32_t octave = (int32_t)x;
    float pos, ratio;
    uint32_t i;
    fm_bits_t scale;
    if ((float)octave > x)
        octave--;
    pos = (x - (float)octave) * 512.0f;
    i = (uint32_t)pos;
    ratio = P5S_EXP2[i] + (P5S_EXP2[i + 1u] - P5S_EXP2[i]) * (pos - (float)i);
    scale.u = (uint32_t)(octave + 127) << 23;
    return ratio * scale.f;
}

static void p5s_mod_samples(p5s_part_t *s, const uint8_t *p, uint32_t inc, float amount, float mix)
{
    uint32_t phase = s->lfo, i;
    if (!s->mod_noise)
        s->mod_noise = 0x517953;
    if (amount == 0.0f) {
        for (i = 0; i < CTL * P5S_OVERSAMPLE; i++) {
            (void)noise32(&s->mod_noise);
            s->wheel[i] = 0.0f;
            s->wheel_pitch[i] = 1.0f;
            phase += inc;
        }
    } else {
        for (i = 0; i < CTL * P5S_OVERSAMPLE; i++) {
            float noise = (float)(int32_t)(noise32(&s->mod_noise) >> 8) * (1.0f / 16777216.0f) - 0.5f;
            float w = (p5s_lfo_wave(phase, p) * (1.0f - mix) + noise * mix) * amount;
            s->wheel[i] = w;
            s->wheel_pitch[i] = p5s_pitch_ratio(w * (470.0f / 1200.0f));
            phase += inc;
        }
    }
    s->lfo = phase;
    s->lfo_value = (int32_t)(p5s_lfo_wave(phase, p) * 32768.0f);
}

static void p5s_cache_update(track_t *t, p5s_part_t *s, const uint8_t *p)
{
    uint32_t k, tr = (uint32_t)(t - trk) % NPART;
    const uint8_t *q;
    int curtis;
    p5s_render_params_t *c;
    int32_t cut, res;
    if (!s->base_valid) {
        int all_zero = 1;
        for (k = 0; k < 8u; k++)
            if (t->p[P_E0 + k] != 0) all_zero = 0;
        if (all_zero && (p[P5S_CUTOFF] | p[P5S_LEVEL_A] | p[P5S_LEVEL_B]) != 0u)
            p5s_sync_e_from_patch(t);
    }
    if (s->base_valid && !memcmp(s->input_key, p, 55u) && !memcmp(s->base_e, t->p + P_E0, sizeof s->base_e))
        return;
    /* Bidirectional mirror: if user/HOME/MOD/MUTATE edited P_E0..P_E7, write back to p5s_patch. */
    if (s->base_valid && memcmp(s->base_e, t->p + P_E0, sizeof s->base_e) != 0) {
        uint8_t *wr = p5s_patch[tr].raw;
        if (t->p[P_E0] != s->base_e[0]) wr[P5S_CUTOFF]    = (uint8_t)clamp(t->p[P_E0], 0, 127);
        if (t->p[P_E1] != s->base_e[1]) wr[P5S_RESONANCE] = (uint8_t)clamp(t->p[P_E1], 0, 127);
        if (t->p[P_E2] != s->base_e[2]) wr[P5S_FREQ_A]    = (uint8_t)((clamp(t->p[P_E2], -12, 36) + 12) * 2);
        if (t->p[P_E3] != s->base_e[3]) {
            wr[P5S_FREQ_B] = wr[P5S_KEY_B]
                ? (uint8_t)((clamp(t->p[P_E3], -12, 36) + 12) * 2)
                : (uint8_t)clamp((clamp(t->p[P_E3], -12, 36) + 12) * 127 / 48, 0, 127);
        }
        if (t->p[P_E4] != s->base_e[4]) wr[P5S_PW_A]    = (uint8_t)clamp(t->p[P_E4], 0, 127);
        if (t->p[P_E5] != s->base_e[5]) wr[P5S_PW_B]    = (uint8_t)clamp(t->p[P_E5], 0, 127);
        if (t->p[P_E6] != s->base_e[6]) wr[P5S_LEVEL_A] = (uint8_t)clamp(t->p[P_E6], 0, 127);
        if (t->p[P_E7] != s->base_e[7]) wr[P5S_LEVEL_B] = (uint8_t)clamp(t->p[P_E7], 0, 127);
        p = wr;
    }
    memcpy(s->input_key, p, 55u);
    for (k = 0; k < 55u; k++)
        s->value[k] = (uint8_t)p5s_val(p, k);
    memcpy(s->base_e, t->p + P_E0, sizeof s->base_e);
    s->base_valid = 1;
    q = s->value;
    curtis = !!p[P5S_FILTER_REV];
    c = &s->base;
    s->coarse_a = clamp(t->p[P_E2], -12, 36) * 16;
    s->coarse_b = p[P5S_KEY_B] ? (clamp(t->p[P_E3], -12, 36) * 16) : ((clamp(q[P5S_FREQ_B], 0, 96) / 2 - 12) * 16);
    s->fixed_b = 12 * 16 + q[P5S_FREQ_B] * 108 * 16 / 127;
    s->fine_b = q[P5S_FINE_B] * 100 / 128;
    cut = clamp(t->p[P_E0], 0, 127);
    res = clamp(t->p[P_E1], 0, 127);
    c->cut = (float)(1618 + cut * 236 + (curtis ? 0 : (127 - cut > 66 ? 66 : 127 - cut) * 38)) / 256.0f;
    c->k = (float)(res * (curtis ? 19200 : 18800) / 127) / 4096.0f;
    c->filter_gain = (float)(32767 - res * (curtis ? 100 : 45)) / 32768.0f;
    c->env_amount = (float)(q[P5S_ENV_FILTER] * 165) / 256.0f;
    c->pa_env = (float)(q[P5S_POLY_ENV] * 85) / 4096.0f;
    c->pa_b = (float)(q[P5S_POLY_B] * 35) / 4096.0f;
    c->pf_env = (float)(q[P5S_POLY_ENV] * 226) / 256.0f;
    c->pf_b = (float)(q[P5S_POLY_B] * 226) / 256.0f;
    c->pw_env = (float)(q[P5S_POLY_ENV] * 64) / 32768.0f;
    c->pw_b = (float)(q[P5S_POLY_B] * 258) / 32768.0f;
    c->pwm_a = (float)(clamp(t->p[P_E4], 0, 127) * 258) / 32768.0f;
    c->pwm_b = (float)(clamp(t->p[P_E5], 0, 127) * 258) / 32768.0f;
    c->la = (float)(clamp(t->p[P_E6], 0, 127) * 258) / 32768.0f;
    c->lb = (float)(clamp(t->p[P_E7], 0, 127) * 258) / 32768.0f;
    c->ln = (float)(q[P5S_NOISE] * 258) / 32768.0f;
    c->wheel = s->wheel;
    c->wheel_pitch = s->wheel_pitch;
}

static void p5s_block(track_t *t)
{
    p5s_part_t *s = p5s_part((uint32_t)(t - trk));
    const uint8_t *p = p5s_patch_of(t)->raw;
    uint32_t inc, live = 0, i;
    float amount;
    p5s_cache_update(t, s, p);
    inc = P5S_LFO_INC[p5s_val(p, P5S_LFO_RATE)] / P5S_OVERSAMPLE;
    for (i = 0; i < P5S_POLY; i++)
        live |= t->v[i].active;
    if (!live) {
        if (!s->mod_noise)
            s->mod_noise = 0x517953;
        for (i = 0; i < CTL * P5S_OVERSAMPLE; i++)
            (void)noise32(&s->mod_noise);
        s->lfo += inc * (CTL * P5S_OVERSAMPLE);
        s->lfo_value = (int32_t)(p5s_lfo_wave(s->lfo, p) * 32768.0f);
        return;
    }
    amount = P5S_AMOUNT[clamp(p5s_val(p, P5S_LFO_INITIAL) + (int32_t)t->mw + (p[P5S_PRESS_LFO] ? (int32_t)t->at : 0), 0, 127)];
    p5s_mod_samples(s, p, inc, amount, (float)p5s_val(p, P5S_WHEEL_MIX) * (1.0f / 127.0f));
}

static inline float p5s_filter_core(p5s_voice_t *s, float input, float cutoff, float k, float gain, int curtis)
{
    float g, g2, g3, g4, reciprocal, sigma, u;
    cutoff = fm_clampf(cutoff, 0.0f, 127.0f);
    if (s->coeff_valid && cutoff == s->coeff_cut && k == s->coeff_k) {
        g = s->coeff_g[0];
        g2 = s->coeff_g[1];
        g3 = s->coeff_g[2];
        g4 = s->coeff_g[3];
        reciprocal = s->coeff_inv;
    } else {
        uint32_t i = (uint32_t)cutoff;
        g = P5S_TPT_G[i];
        if (i < 127u)
            g += (P5S_TPT_G[i + 1u] - g) * (cutoff - (float)i);
        g2 = g * g;
        g3 = g2 * g;
        g4 = g3 * g;
        reciprocal = 1.0f / (1.0f + k * g4);
        s->coeff_g[0] = g;
        s->coeff_g[1] = g2;
        s->coeff_g[2] = g3;
        s->coeff_g[3] = g4;
        s->coeff_cut = cutoff;
        s->coeff_k = k;
        s->coeff_inv = reciprocal;
        s->coeff_valid = 1;
    }
    sigma = (1.0f - g) * (g3 * s->z[0] + g2 * s->z[1] + g * s->z[2] + s->z[3]);
    u = p5s_softclip((input * gain - k * sigma) * reciprocal);
#define P5S_STAGE(j, clip) do {                                   \
        float delta = g * (u - s->z[j]);                          \
        float y = s->z[j] + delta;                                \
        s->z[j] = fm_clampf(y + delta, -1.83105469f, 1.83105469f);\
        if (fm_fabsf(s->z[j]) < 1e-20f) s->z[j] = 0.0f;           \
        u = clip(y);                                              \
    } while (0)
#define P5S_LINEAR(y) (y)
    if (curtis) {
        P5S_STAGE(0, P5S_LINEAR);
        P5S_STAGE(1, P5S_LINEAR);
        P5S_STAGE(2, P5S_LINEAR);
        P5S_STAGE(3, P5S_LINEAR);
    } else {
        P5S_STAGE(0, p5s_softclip);
        P5S_STAGE(1, p5s_softclip);
        P5S_STAGE(2, p5s_softclip);
        P5S_STAGE(3, p5s_softclip);
    }
#undef P5S_LINEAR
#undef P5S_STAGE
    return p5s_softclip(u);
}

static inline float p5s_wave(uint32_t phase, uint32_t inc, uint32_t pw, int saw, int pulse, int tri, float *triangle)
{
    float y = 0.0f, a, square = 0.0f;
    if (!saw && !pulse && !tri)
        return 0.0f;
    a = p5s_osc_saw(phase, inc);
    if (saw)
        y += a * 0.5f;
    if (pulse) {
        square = (a - p5s_osc_saw(phase + pw, inc)) * 0.5f;
        y += square;
    }
    if (tri) {
        if (!pulse || pw != 0x80000000u)
            square = (a - p5s_osc_saw(phase + 0x80000000u, inc)) * 0.5f;
        *triangle = fm_clampf(*triangle * (32767.0f / 32768.0f) + square * (float)inc * (8.0f / 4294967296.0f),
                              -1.220703125f, 1.220703125f);
        y += *triangle * 0.5f;
    }
    return y;
}

static inline float p5s_sync_frac(uint32_t distance, uint32_t inc)
{
    return inc ? fm_minf((float)distance / (float)inc, 1.0f) : 0.0f;
}

static inline uint32_t p5s_pw(float value)
{
    return (uint32_t)(fm_clampf(value, 0.03125f, 31743.0f / 32768.0f) * 4294967296.0f);
}

static inline uint32_t p5s_inc(uint32_t base, float x)
{
    float y;
    if (!x)
        return base;
    y = (float)base * p5s_pitch_ratio(fm_clampf(x, -8.0f, 6.0f));
    return (uint32_t)fm_clampf(y, 1.0f, 1932735232.0f);
}

static inline uint32_t p5s_wheel_inc(uint32_t base, float ratio)
{
    if (ratio == 1.0f)
        return base;
    return (uint32_t)fm_minf((float)base * ratio, 1932735232.0f);
}

#define P5S_COUPLE 0.0007121256f   /* 5 Hz coupling capacitor at 44.1 kHz */
#define P5S_VEL_SLEW (32767 / 8)

static void p5s_samples(p5s_voice_t *__restrict s, const uint8_t *__restrict p,
                        int32_t *__restrict out, uint32_t n, const vmod_t *m,
                        const p5s_render_params_t *c)
{
    int32_t last = 0;
    float coupling = s->coupling;
    float og = s->onset_gain;
    uint32_t fixed_pw_b = p5s_pw(c->pwm_b), i, os;
    for (i = 0; i < n; i++) {
        float time = (float)(i + 1u) * (1.0f / (float)n);
        float fe = c->f0 + (c->f1 - c->f0) * time;
        float ae = c->a0 + (c->a1 - c->a0) * time;
        float pg = c->poly0 + (c->poly1 - c->poly0) * time;
        float sum = 0.0f, gain, amp;
        float os_buf[P5S_OVERSAMPLE];
        for (os = 0; os < P5S_OVERSAMPLE; os++) {
            float noise = (float)(int32_t)(noise32(&s->noise) >> 8) * (1.0f / 16777216.0f) - 0.5f;
            float lfo = c->wheel[i * P5S_OVERSAMPLE + os];
            float wheel_pitch = c->wheel_pitch[i * P5S_OVERSAMPLE + os];
            uint32_t db = p[P5S_WHEEL_FREQ_B] ? p5s_wheel_inc(c->ib, wheel_pitch) : c->ib;
            float b = p5s_wave(s->phase[1], db,
                               p[P5S_WHEEL_PW_B] ? p5s_pw(c->pwm_b + lfo) : fixed_pw_b,
                               p[P5S_SAW_B], p[P5S_PULSE_B], p[P5S_TRI_B], &s->triangle);
            float bn = b * 2.0f;
            uint32_t da = p[P5S_POLY_FREQ] ? p5s_inc(c->ia, fe * c->pa_env + bn * c->pa_b) : c->ia;
            uint32_t pw, nb, na;
            float unused = 0.0f, a, x, fc;
            if (p[P5S_WHEEL_FREQ_A])
                da = p5s_wheel_inc(da, wheel_pitch);
            pw = p5s_pw(c->pwm_a + (p[P5S_POLY_PW] ? fe * c->pw_env + b * c->pw_b : 0.0f)
                        + (p[P5S_WHEEL_PW_A] ? lfo : 0.0f));
            a = p5s_wave(s->phase[0], da, pw, p[P5S_SAW_A], p[P5S_PULSE_A], 0, &unused) + s->sync_tail;
            s->sync_tail = 0.0f;
            nb = s->phase[1] + db;
            na = s->phase[0] + da;
            if (p[P5S_SYNC] && nb < s->phase[1] && db) {
                float frac = p5s_sync_frac(0u - s->phase[1], db), remain = 1.0f - frac;
                uint32_t at = s->phase[0] + (uint32_t)((float)da * frac);
                float before = p5s_wave(at, 0, pw, p[P5S_SAW_A], p[P5S_PULSE_A], 0, &unused);
                float after = p5s_wave(0, 0, pw, p[P5S_SAW_A], p[P5S_PULSE_A], 0, &unused);
                float jump = (after - before) * 0.5f;
                a += jump * remain * remain;
                s->sync_tail = -jump * frac * frac;
                na = (uint32_t)((float)da * remain);
            }
            s->phase[0] = na;
            s->phase[1] = nb;
            x = a * c->la + b * c->lb + noise * c->ln;
            fc = c->cut + fe * c->filter_velocity * c->env_amount;
            if (p[P5S_POLY_FILTER])
                fc += fe * c->pf_env + bn * c->pf_b;
            if (p[P5S_WHEEL_FILTER])
                fc += lfo * 112.0f;
            os_buf[os] = p5s_filter_core(s, fm_tanh_adaa1(x, &s->adaa_x1, &s->adaa_F1), fc, c->k, c->filter_gain, !!p[P5S_FILTER_REV]);
        }
#if !defined(__PI32V2__)
        if (P5S_OVERSAMPLE == 2u) {
            sum = dsp_hiir_2x_down(&s->hiir, os_buf[0], os_buf[1]);
        } else {
            for (os = 0; os < P5S_OVERSAMPLE; os++)
                sum += os_buf[os];
            sum *= (1.0f / (float)P5S_OVERSAMPLE);
        }
#else
        for (os = 0; os < P5S_OVERSAMPLE; os++)
            sum += os_buf[os];
        sum *= (1.0f / (float)P5S_OVERSAMPLE);
#endif
        coupling += (sum - coupling) * P5S_COUPLE;
        sum -= coupling;
        if (og < 1.0f) { og += (1.0f / 160.0f); if (og > 1.0f) og = 1.0f; } /* ~3.6 ms click-free onset ramp */
        gain = ae * og * pg * (1.0f + (float)s->amp_drift / 32768.0f);
        amp = ((float)m->amp0 + (float)(m->amp1 - m->amp0) * time) * (1.0f / 32768.0f);
        last = (int32_t)(sum * gain * amp * (2.0f * (float)VOICE_FS));
        out[i] += last;
    }
    s->onset_gain = og;
    s->last_pcm = last;
    s->coupling = p5s_flush(coupling);
}

static void p5s_render(track_t *t, voice_t *v, int32_t *out, uint32_t n, const vmod_t *m)
{
    p5s_voice_t *s = p5s_voice(t, v);
    p5s_part_t *part = p5s_part((uint32_t)(t - trk));
    const uint8_t *p = p5s_patch_of(t)->raw;
    const uint8_t *q;
    float f0, a0, f1, a1, velocity_was, velocity_now, width_mod;
    int curtis;
    int32_t glide = 0, pitch_a, pitch_b, filter_velocity, cut;
    uint32_t ia, ib;
    const p5s_render_params_t *base;
    p5s_render_params_t c;

    if (!v->active && !m->amp1) {
        if (n > 1u) {
            int32_t step = s->last_pcm / (int32_t)(n - 1u);
            uint32_t i;
            for (i = 0; i < n - 1u; i++)
                out[i] += s->last_pcm - step * (int32_t)i;
        }
        s->last_pcm = 0;
        return;
    }
    if (!part->base_valid)
        p5s_cache_update(t, part, p);
    q = part->value;
    f0 = s->filter_prev;
    a0 = s->amp_prev;
    curtis = !!p[P5S_FILTER_REV];
    f1 = p5s_env_tick(&s->filter, v->gate, p, P5S_ATTACK_FILTER, P5S_DECAY_FILTER,
                      P5S_SUSTAIN_FILTER, P5S_RELEASE_FILTER, s->env_drift, q, !curtis, 0);
    a1 = p5s_env_tick(&s->amp, v->gate, p, P5S_ATTACK_AMP, P5S_DECAY_AMP,
                      P5S_SUSTAIN_AMP, P5S_RELEASE_AMP, s->env_drift, q, 0, 1);
    s->filter_prev = f1;
    s->amp_prev = a1;

    if (p[P5S_GLIDE]) {
        int32_t target = v->pitch16, d = target - s->glide_pitch;
        int32_t step = (int32_t)(ENV_LIN[q[P5S_GLIDE]] >> 14);
        if (step < 1)
            step = 1;
        s->glide_pitch += clamp(d, -step, step);
        glide = s->glide_pitch - v->pitch_cur;
    } else {
        s->glide_pitch = v->pitch16;
    }

    pitch_a = m->pitch16 + glide + part->coarse_a;
    pitch_b = p[P5S_KEY_B] ? m->pitch16 + glide + part->coarse_b : part->fixed_b;
    ia = cents_inc(pitch_a, s->drift, m->fine) / P5S_OVERSAMPLE;
    ib = cents_inc(pitch_b, part->fine_b - s->drift, m->fine) / P5S_OVERSAMPLE;
    if (p[P5S_LOW_B])
        ib >>= 7;

    filter_velocity = p[P5S_VEL_FILTER] ? (int32_t)v->mvel * 258 : 32767;
    velocity_was = (float)s->vel_amp * (1.0f / 32768.0f);
    s->vel_amp += clamp((p[P5S_VEL_AMP] ? (int32_t)v->mvel * 258 : 32767) - s->vel_amp, -P5S_VEL_SLEW, P5S_VEL_SLEW);
    velocity_now = (float)s->vel_amp * (1.0f / 32768.0f);

    cut = m->cutoff + s->filter_drift;
    cut += (m->pitch16 - 36 * 16) * clamp(p[P5S_KEY_FILTER], 0, 2) * P5S_KEYTRACK_HALF_Q7 / 128;
    if (p[P5S_PRESS_FILTER])
        cut += (int32_t)t->at * 96;

    base = &part->base;
    width_mod = (float)(m->shape - (64 << 8)) / 32768.0f;
    c.f0 = f0;
    c.a0 = a0 * velocity_was;
    c.f1 = f1;
    c.a1 = a1 * velocity_now;
    c.cut = base->cut + (float)cut / 256.0f;
    c.k = base->k;
    c.filter_gain = base->filter_gain;
    c.filter_velocity = (float)filter_velocity / 32768.0f;
    {
        float poly_target = 1.0f;
        uint32_t seen[4] = { 0u, 0u, 0u, 0u };
        uint32_t n_notes = 0u, kv;
        for (kv = 0u; kv < NVOICE; kv++) {
            if (t->v[kv].gate || t->v[kv].env || t->v[kv].env_out) {
                uint32_t nt = (uint32_t)t->v[kv].note & 127u;
                uint32_t bit = 1u << (nt & 31u);
                if (!(seen[nt >> 5] & bit)) {
                    seen[nt >> 5] |= bit;
                    n_notes++;
                }
            }
        }
        if (n_notes > 1u)
            poly_target = fm_rsqrtf(0.45f + 0.55f * (float)n_notes);
        float poly_cur = s->poly_gain_prev > 0.0f ? s->poly_gain_prev : poly_target;
        float poly_next = poly_cur + (poly_target - poly_cur) * 0.15f;
        c.poly0 = poly_cur;
        c.poly1 = poly_next;
        s->poly_gain_prev = poly_next;
    }
    c.env_amount = base->env_amount;
    c.pa_env = base->pa_env;
    c.pa_b = base->pa_b;
    c.pf_env = base->pf_env;
    c.pf_b = base->pf_b;
    c.pw_env = base->pw_env;
    c.pw_b = base->pw_b;
    c.pwm_a = base->pwm_a + width_mod;
    c.pwm_b = base->pwm_b + width_mod;
    c.la = base->la;
    c.lb = base->lb;
    c.ln = base->ln;
    c.ia = ia;
    c.ib = ib;
    c.wheel = part->wheel;
    c.wheel_pitch = part->wheel_pitch;

    p5s_samples(s, p, out, n, m, &c);
}

#define P5S_PR(idx, nm, d, c, dl, r, pt) \
    {nm, {0, 0, 0, 0, 0, 0, 0, 0}, {0, 60, 127, 35}, 0, 0, FX(d, c, dl, r), PAT(pt)}

static const preset_t P5S_PRESETS[] = {
    P5S_PR( 0, "P5 INIT",       0,  0,  0,  0, 4),
    P5S_PR( 1, "REV4 BRASS",    0, 20,  4, 12, 6),
    P5S_PR( 2, "REV2 SSI BRASS",  0, 24,  4, 14, 6),
    P5S_PR( 3, "SYNC LEAD",     8, 12,  8, 10, 4),
    P5S_PR( 4, "POLYMOD LEAD",  6, 10,  8, 10, 4),
    P5S_PR( 5, "UNISON MONO",  10,  0,  6,  8, 4),
    P5S_PR( 6, "VINTAGE SAW",   0, 30,  6, 14, 6),
    P5S_PR( 7, "DUAL PULSE",    0, 35,  6, 14, 6),
    P5S_PR( 8, "P5 STRINGS",    0, 52,  6, 18, 5),
    P5S_PR( 9, "PROPHET WARM PAD",  0, 46,  8, 18, 5),
    P5S_PR(10, "REV1 DRIFT",    0, 50,  8, 20, 5),
    P5S_PR(11, "PWM VELVET",    0, 48,  6, 18, 5),
    P5S_PR(12, "DARK CINEMA",   0, 36,  8, 20, 5),
    P5S_PR(13, "SLOW SWEEP",    0, 40,  8, 18, 5),
    P5S_PR(14, "NOISE BREEZE",  0, 42, 10, 20, 5),
    P5S_PR(15, "SHIMMER POLY",  0, 46, 10, 18, 5),
    P5S_PR(16, "PROPHET CLAV",  6,  0,  4,  8, 6),
    P5S_PR(17, "PROPHET E-PIANO",    0, 36,  6, 14, 6),
    P5S_PR(18, "HARPSICHORD",   0, 10,  4, 12, 3),
    P5S_PR(19, "SHORT PLUCK",   0, 18,  8, 12, 3),
    P5S_PR(20, "P5 MARIMBA",    0, 12,  8, 14, 3),
    P5S_PR(21, "SSI BELLS",     0, 20, 10, 16, 7),
    P5S_PR(22, "POLYMOD CHIMES",  0, 24, 10, 16, 7),
    P5S_PR(23, "GLASS KEYS",    0, 28,  8, 14, 7),
    P5S_PR(24, "FUNK BASS",     8,  0,  2,  6, 2),
    P5S_PR(25, "SYNC SUB BASS", 10,  0,  2,  6, 8),
    P5S_PR(26, "PROPHET RESO ACID", 16,  0,  6,  8, 1),
    P5S_PR(27, "LOW-FREQ SWEEP",   0, 28, 10, 16, 5),
    P5S_PR(28, "SELF-OSC PERC",  0, 10,  8, 14, 3),
    P5S_PR(29, "RING POLYMOD",  8, 20,  8, 14, 7),
    P5S_PR(30, "WHEEL NOISE",   0, 34, 10, 18, 5),
    P5S_PR(31, "DRIFT DRONE",   0, 44, 10, 20, 5),
    /* 32..37: Folded standout PROPHET presets */
    P5S_PR(32, "PROPHET BRASS CL",   0, 20,  4, 10, 6),
    P5S_PR(33, "PROPHET SYNC SWEEP",   0,  0,  8, 10, 4),
    P5S_PR(34, "PROPHET PMOD BELL",   0, 10,  8, 16, 7),
    P5S_PR(35, "PROPHET WAH SWEEP",    0, 20,  8, 12, 4),
    P5S_PR(36, "OBERHEIM PROPHET",     0, 36,  8, 16, 5),
    P5S_PR(37, "PROPHET TIDES PAD",    4, 24,  8, 14, 3),
    /* 38..55: +18 Vintage Classics (Rev 1/2 SSI & Rev 3/4 Curtis) */
    P5S_PR(38, "P5 REV1 BRASS",        0, 26, 10, 36, 6),
    P5S_PR(39, "P5 FANFARE",           0, 24, 12, 38, 6),
    P5S_PR(40, "P5 HORN SWELL",        0, 34, 18, 48, 5),
    P5S_PR(41, "P5 POLYMOD BELL",      0, 22, 34, 58, 7),
    P5S_PR(42, "P5 GONG CHIME",        0, 26, 38, 62, 7),
    P5S_PR(43, "P5 SYNC SCREAM",      10, 14, 32, 28, 4),
    P5S_PR(44, "P5 CARS LEAD",         8, 12, 28, 24, 4),
    P5S_PR(45, "P5 OB-SYNC",           6, 22, 30, 34, 4),
    P5S_PR(46, "P5 SILK PAD",          0, 48, 20, 62, 5),
    P5S_PR(47, "P5 POLY STRINGS",      0, 56, 16, 58, 5),
    P5S_PR(48, "P5 SOLINA PAD",        0, 64, 18, 60, 5),
    P5S_PR(49, "P5 GLASS PAD",         0, 42, 30, 66, 5),
    P5S_PR(50, "P5 FUNK CLAV",         8,  0, 12, 18, 6),
    P5S_PR(51, "P5 WURLI KEYS",        4, 30, 16, 38, 6),
    P5S_PR(52, "P5 UNISON SUB",       12,  0,  6, 12, 2),
    P5S_PR(53, "P5 MOOGISH BASS",     10,  0,  4, 10, 2),
    P5S_PR(54, "P5 PROG PLUCK",        0, 20, 30, 38, 3),
    P5S_PR(55, "P5 SCI-FI SWEEP",      0, 30, 38, 56, 5),
    P5S_PR(56, "ARENA ROCK POLY",      6, 32, 26, 48, 6),
};
#undef P5S_PR
_Static_assert(NELEM(P5S_PRESETS) == P5S_NRECIPES + NELEM(P5F_RECIPES), "P5S_PRESETS count must match recipes");

static const engine_t ENG_P5_SAADET = {
    .name = "P5",
    .page_title = {"FILTER/TUNE", "PW/MIX"},
    .edit = {
        {"CUT",  F_INT,  0,   127, 127, 0, 0},
        {"RES",  F_INT,  0,   127,   0, 0, 0},
        {"TUNA", F_SEMI, -12,  36,   0, 0, 0},
        {"TUNB", F_SEMI, -12,  36,   0, 0, 0},
        {"PWA",  F_INT,  0,   127,  64, 0, 0},
        {"PWB",  F_INT,  0,   127,  64, 0, 0},
        {"MIXA", F_INT,  0,   127, 127, 0, 0},
        {"MIXB", F_INT,  0,   127,   0, 0, 0},
    },
    .presets = P5S_PRESETS,
    .npresets = NELEM(P5S_PRESETS),
    .note_on = p5s_note_on,
    .render = p5s_render,
    .done = p5s_done,
    .block = p5s_block,
    .knob = {P_E0, P_E1, P_E6, P_E7},
    .poly = P5S_POLY,
    .ownenv = 1,
    .mem = sizeof(p5s_part_t),
};
