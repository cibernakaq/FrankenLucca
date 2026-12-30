/* SPDX-License-Identifier: MPL-2.0 OR GPL-3.0-only */
/* FL-Provenance: ORIGINAL_SOLO_AUTHORED */
/* Pure C11 multi-instance synthesis kernel contract for FrankenLucca original DSP.
 * Strictly zero dependency on core.h, dsp_float.h, ul_dsp_compat.h, or any GPL shell. */
#ifndef FL_ORIG_DSP_H
#define FL_ORIG_DSP_H

#include <stddef.h>
#include <stdint.h>
#include <string.h>
#include "../fl_simd.h"
#include "fl_orig_math.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef struct {
    float    sample_rate;   /* e.g. 44100.0f or 48000.0f */
    float    freq_hz;       /* voice fundamental pitch in Hz */
    float    pitch_mul;     /* block pitch modulation ratio (1.0f = nominal) */
    float    vel;           /* 0..1 */
    float    vel_raw;       /* 0..127 MIDI velocity */
    float    aftertouch;    /* 0..1 */
    int32_t  mod_cutoff;    /* bipolar filter/brightness modulation offset (raw Felucca vmod scale) */
    int32_t  mod_timbre;    /* bipolar timbre/index modulation offset (raw Felucca vmod scale) */
    int32_t  env_amp_q15;   /* optional host amp env gain (Q15, 0..32768) */
    int16_t  p[8];          /* normalized engine parameters E0..E7 (0..127) */
    uint8_t  note;          /* MIDI note 0..127 */
    uint8_t  preset_idx;    /* active preset index */
    uint8_t  gate;          /* 1 = held, 0 = released */
    uint8_t  pad_;
} fl_orig_voice_in_t;

typedef struct {
    const char *id;
    size_t      state_bytes;
    void (*init)(void *state, float sample_rate, uint32_t seed);
    void (*note_on)(void *state, const fl_orig_voice_in_t *in);
    void (*render_f32)(void *state, const fl_orig_voice_in_t *in,
                       float *out_l, float *out_r, uint32_t frames);
} fl_orig_kernel_vtable_t;

#ifdef __cplusplus
}
#endif

#endif /* FL_ORIG_DSP_H */
