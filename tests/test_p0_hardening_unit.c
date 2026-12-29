/* SPDX-License-Identifier: GPL-3.0-only
 * Targeted P0 hardening unit tests (Etapa 1 / Ola 1):
 *   1. ul_rt_telem.h atomic double-buffer read/write commit
 *   2. ul_usr_export_wav() rejects cap in [64..111] when smpl chunk is present (no uint32 underflow / OOB)
 *   3. ul_usr_load_wav() safely handles IEEE float32 NaN/Inf samples without UB
 */
#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#ifndef FS
#define FS 44100u
#endif

#include "../firmware/src/unleashed/ul_rt_telem.h"
#include "../firmware/src/unleashed/lote07/ul_usr_smp.h"

static int g_fails = 0;

static void check(const char *name, int cond)
{
    if (cond) {
        printf("PASS: %s\n", name);
    } else {
        printf("FAIL: %s\n", name);
        g_fails++;
    }
}

static uint32_t build_f32_wav(uint8_t *out, uint32_t frames)
{
    uint32_t data_bytes = frames * 4u;
    uint32_t total = 44u + data_bytes;
    memcpy(out + 0, "RIFF", 4u);
    ul_wav_wr32(out + 4, total - 8u);
    memcpy(out + 8, "WAVEfmt ", 8u);
    ul_wav_wr32(out + 16, 16u);
    ul_wav_wr16(out + 20, 3u); /* IEEE float */
    ul_wav_wr16(out + 22, 1u); /* mono */
    ul_wav_wr32(out + 24, 44100u);
    ul_wav_wr32(out + 28, 44100u * 4u);
    ul_wav_wr16(out + 32, 4u);
    ul_wav_wr16(out + 34, 32u);
    memcpy(out + 36, "data", 4u);
    ul_wav_wr32(out + 40, data_bytes);
    for (uint32_t i = 0u; i < frames; i++) {
        float v = (i == 5u) ? NAN : ((i == 6u) ? INFINITY : ((i == 7u) ? -INFINITY : 0.25f));
        memcpy(out + 44u + i * 4u, &v, 4u);
    }
    return total;
}

int main(void)
{
    /* 1. Atomic RT telemetry double-buffer */
    ul_rt_telem_t *tw = NULL;
    ul_rt_telem_write_begin(&tw);
    memset(tw, 0, sizeof *tw);
    tw->ws_knob_delta[0] = 0.75f;
    tw->trk_peak[7] = 0.42f;
    ul_rt_telem_write_commit();
    float rd48[UL_RT_TELEM_FLOATS];
    ul_rt_telem_read_f32(rd48);
    check("ul_rt_telem commit & acquire read",
          fabsf(rd48[0] - 0.75f) < 1e-6f && fabsf(rd48[47] - 0.42f) < 1e-6f);

    /* 2. WAV float32 NaN/Inf clamping */
    uint8_t wav[44 + 64 * 4];
    uint32_t wlen = build_f32_wav(wav, 64u);
    int loaded = ul_usr_import_wav(0u, wav, wlen, "NAN_TEST");
    check("ul_usr_import_wav loads float32 with NaN/Inf", loaded == 1);
    check("NaN clamped to 0", ul_usr_pcm[0][5] == 0);
    check("+Inf clamped to +32767", ul_usr_pcm[0][6] == 32767);
    check("-Inf clamped to -32767", ul_usr_pcm[0][7] == -32767);

    /* 3. ul_usr_export_wav underflow guard with smpl chunk (44 + 68 = 112 bytes header) */
    ul_usr_meta[0].loop_on = 1u;
    ul_usr_meta[0].loop_s = 0u;
    ul_usr_meta[0].loop_e = 64u;
    uint8_t guard[256];
    memset(guard, 0xA5, sizeof guard);
    uint32_t bad_cap = ul_usr_export_wav(0u, guard, 80u);
    check("ul_usr_export_wav rejects cap=80 with loop smpl chunk", bad_cap == 0u);
    int untouched = 1;
    for (size_t i = 0; i < sizeof guard; i++) {
        if (guard[i] != 0xA5) { untouched = 0; break; }
    }
    check("ul_usr_export_wav did not write past cap=80", untouched);

    uint32_t ok_len = ul_usr_export_wav(0u, guard, sizeof guard);
    check("ul_usr_export_wav succeeds with cap=256", ok_len > 112u && ok_len <= sizeof guard);

    printf("\nP0 hardening unit tests failures: %d\n", g_fails);
    return g_fails == 0 ? 0 : 1;
}
