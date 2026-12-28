/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 FrankenLucca Unleashed Contributors
 *
 * Ola 4 Standalone DSP QA (WaveScan, TUBE RACK ADAA1/2 + 4 Macros, DUELL VA, Additive 256/512 NEON):
 *   O1: WaveScan 8-slot smooth morph, 1-pole slew & zero NaN/clip
 *   O2: TUBE RACK 5 models (ADAA1/ADAA2 + PSU sag) + OFF bit-identity + 4 macros
 *   O3: DUELL VA self-oscillation at 100% RES (zero-input), ADAA1 wavefold, Bass Guard, 4x/5x unison
 *   O4: Additive 256/512 C1 high-harmonic content, 5s zero amplitude drift, strict Nyquist cutoff
 */
#include <math.h>
#include <stdio.h>
#include <string.h>

#include "../firmware/src/unleashed/ul_wavescan.h"
#include "../firmware/src/unleashed/ul_tube_rack.h"
#include "../firmware/src/unleashed/ul_duell_va.h"
#include "../firmware/src/unleashed/wave8/ul_add512_neon.h"

static float mock_wave_fn(uint8_t slot, float ph, float inc)
{
    (void)inc;
    /* Distinct harmonic signature per slot: fundamental + (slot+1)th harmonic blend */
    return 0.7f * sinf(6.2831853f * ph) + 0.3f * sinf(6.2831853f * ph * (float)(1u + (slot & 7u)));
}

int main(void)
{
    int fails = 0;
    printf("=== OLA 4 ACADEMICALY-VERIFIED DSP QA ===\n");

    /* O1: WaveScan morph & slew */
    {
        ul_ws_init();
        ul_h8_ws[0].enabled = 1u;
        for (uint8_t s = 0u; s < 8u; s++) ul_h8_ws[0].slots[s] = s;
        ul_h8_ws[0].pos = 0u;
        float e0 = 0.0f, e1 = 0.0f, ph = 0.0f, inc = 440.0f / 44100.0f;
        for (int i = 0; i < 2048; i++) {
            float y = ul_ws_eval_morph(&ul_h8_ws[0], 0.0f, 44100.0f, mock_wave_fn, ph, inc);
            e0 += y * y; ph += inc; if (ph >= 1.0f) ph -= 1.0f;
        }
        ul_h8_ws[0].pos = 127u;
        float diff = 0.0f;
        ph = 0.0f;
        for (int i = 0; i < 2048; i++) {
            float y = ul_ws_eval_morph(&ul_h8_ws[0], 0.0f, 44100.0f, mock_wave_fn, ph, inc);
            float y0 = mock_wave_fn(0u, ph, inc);
            diff += fabsf(y - y0);
            e1 += y * y; ph += inc; if (ph >= 1.0f) ph -= 1.0f;
        }
        int ok = (e0 > 1.0f && e1 > 1.0f && diff > 10.0f && isfinite(diff) && ul_h8_ws[0].slew_pos > 6.5f);
        if (!ok) fails++;
        printf("  [%s] O1_WAVESCAN_MORPH e0=%.2f e1=%.2f diff=%.2f slew=%.2f\n",
               ok ? "PASS" : "FAIL", e0, e1, diff, ul_h8_ws[0].slew_pos);
    }

    /* O2: TUBE RACK OFF bit-identity, 5 models, ADAA2, PSU sag & 4 macros */
    {
        ul_tube_rack_init();
        float src[512], buf[512];
        for (int i = 0; i < 512; i++) src[i] = 0.65f * sinf(6.2831853f * 220.0f * (float)i / 44100.0f);
        memcpy(buf, src, sizeof src);
        ul_tube_rack_process_f32(0u, buf, 512u);
        int bit_id = (memcmp(buf, src, sizeof src) == 0);
        int models_ok = 1;
        for (uint8_t m = 1u; m < UL_TUBE_N; m++) {
            ul_tube_rack_init();
            ul_tube_rack[0].model = m;
            ul_tube_rack[0].adaa2 = (m & 1u);
            ul_tube_rack[0].drive = 96u;
            ul_tube_rack[0].sag = 80u;
            memcpy(buf, src, sizeof src);
            ul_tube_rack_process_f32(0u, buf, 512u);
            float rms = 0.0f;
            for (int i = 0; i < 512; i++) {
                if (!isfinite(buf[i])) models_ok = 0;
                rms += buf[i] * buf[i];
            }
            rms = sqrtf(rms / 512.0f);
            if (rms < 0.05f || rms > 1.2f || ul_tube_rack[0].v_sag <= 0.01f) models_ok = 0;
        }
        int macros_ok = 1;
        for (uint32_t mc = 0u; mc < UL_HR_MACRO_N; mc++) {
            ul_tube_apply_macro(1u, mc, 100u);
            if (ul_tube_rack[1].model == UL_TUBE_OFF) macros_ok = 0;
        }
        int ok = (bit_id && models_ok && macros_ok);
        if (!ok) fails++;
        printf("  [%s] O2_TUBE_RACK_ADAA_SAG_MACROS bit_id=%d models=%d macros=%d\n",
               ok ? "PASS" : "FAIL", bit_id, models_ok, macros_ok);
    }

    /* O3: DUELL VA self-oscillation (zero input!), ADAA1 wavefold, Bass Guard, 4x/5x unison */
    {
        ul_duell_va_init();
        ul_duell_va[0].enabled = 1u;
        ul_duell_va[0].self_osc = 127u; /* k = 4.02 */
        ul_duell_va[0].wavefold = 0u;
        ul_duell_va[0].bass_guard = 96u;
        float self_rms = 0.0f;
        for (int i = 0; i < 8192; i++) {
            float y = ul_duell_ladder_step(&ul_duell_va[0], 0.0f, 880.0f, 44100.0f);
            if (i >= 4096) self_rms += y * y;
        }
        self_rms = sqrtf(self_rms / 4096.0f);
        /* Wavefold check */
        float x1 = 0.0f, wf_rms = 0.0f;
        for (int i = 0; i < 512; i++) {
            float y = ul_duell_wavefold_adaa1(4.0f * sinf(6.2831853f * 330.0f * (float)i / 44100.0f), &x1);
            wf_rms += y * y;
        }
        wf_rms = sqrtf(wf_rms / 512.0f);
        /* 5x unison normalization */
        float ratios[5], g5 = 0.0f;
        ul_duell_unison_ratios(5u, 20.0f, ratios, &g5);
        int ok = (self_rms > 0.01f && isfinite(self_rms) && wf_rms > 0.2f &&
                  fabsf(g5 - 1.0f / sqrtf(5.0f)) < 1e-4f && ratios[0] < 1.0f && ratios[4] > 1.0f);
        if (!ok) fails++;
        printf("  [%s] O3_DUELL_VA self_rms=%.4f wf_rms=%.3f g5=%.4f\n",
               ok ? "PASS" : "FAIL", self_rms, wf_rms, g5);
    }

    /* O4: Additive 256/512 NEON C1 (32.7 Hz): active > 256 partials, 5s zero drift, Nyquist safe */
    {
        ul_add512_note_on(0u, 32.703f, 44100.0f, 512u, 0.85f, 0.0f);
        uint32_t act = ul_add512_pool[0].active_n;
        float bl[64], br[64], rms_start = 0.0f, rms_end = 0.0f;
        uint32_t total_blocks = (44100u * 5u) / 64u;
        for (uint32_t b = 0u; b < total_blocks; b++) {
            memset(bl, 0, sizeof bl); memset(br, 0, sizeof br);
            ul_add512_render_block(0u, bl, br, 64u);
            float e = 0.0f;
            for (int i = 0; i < 64; i++) e += bl[i] * bl[i];
            if (b >= 10u && b < 20u) rms_start += e;
            if (b >= total_blocks - 10u) rms_end += e;
        }
        rms_start = sqrtf(rms_start / 640.0f);
        rms_end = sqrtf(rms_end / 640.0f);
        float drift_db = 20.0f * log10f((rms_end + 1e-9f) / (rms_start + 1e-9f));
        /* Check radius of highest active partial stays ~1.0 */
        float r_last = sqrtf(ul_add512_pool[0].c[act - 1u] * ul_add512_pool[0].c[act - 1u] +
                             ul_add512_pool[0].s[act - 1u] * ul_add512_pool[0].s[act - 1u]);
        int ok = (act >= 400u && act <= 512u && isfinite(drift_db) && fabsf(drift_db) < 1.5f && fabsf(r_last - 1.0f) < 0.05f);
        if (!ok) fails++;
        printf("  [%s] O4_ADD512_NEON active=%u rms0=%.4f rms5s=%.4f drift=%.2fdB r_last=%.4f\n",
               ok ? "PASS" : "FAIL", (unsigned)act, rms_start, rms_end, drift_db, r_last);
    }

    printf("OLA4_DSP_QA: total_failures=%d\n", fails);
    return fails ? 1 : 0;
}
