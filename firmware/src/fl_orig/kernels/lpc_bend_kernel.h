/* SPDX-License-Identifier: MPL-2.0 OR GPL-3.0-only */
/* FL-Provenance: ORIGINAL_SOLO_AUTHORED */
/* Pure C11 multi-instance #79 LPC-BEND: 10-Pole Lattice LPC Speech & Circuit-Bend Synth.
 * Zero globals, zero heap, zero dependency on core.h / dsp_float.h / ul_dsp_compat.h. */
#ifndef FL_ORIG_LPC_BEND_KERNEL_H
#define FL_ORIG_LPC_BEND_KERNEL_H

#include "../fl_orig_dsp.h"
#include "../fl_orig_wdf.h"

#ifdef __cplusplus
extern "C" {
#endif

#define FL_LPC_WORD_N    16u
#define FL_LPC_PHONEME_N 20u
#define FL_LPC_ORDER     10u
#define FL_LPC_DLY_LEN   32u

enum {
    FL_PH_SIL = 0, FL_PH_AA, FL_PH_AE, FL_PH_EH, FL_PH_IY, FL_PH_IH, FL_PH_OW, FL_PH_UW, FL_PH_ER, FL_PH_AH,
    FL_PH_MM, FL_PH_NN, FL_PH_LL, FL_PH_RR, FL_PH_SS, FL_PH_SH, FL_PH_FF, FL_PH_ZZ, FL_PH_THU, FL_PH_THU2
};

typedef struct {
    float k[FL_LPC_ORDER];
    float gain;
    float unvoiced;
} fl_lpc_phoneme_t;

static const fl_lpc_phoneme_t FL_LPC_PHONEMES[FL_LPC_PHONEME_N] = {
    { { -0.808460f, +0.505823f, -0.301193f, +0.197211f, -0.141468f, +0.123684f, -0.039479f, +0.095114f, +0.082173f, +0.124912f }, 0.8216f, 0.00f },
    { { -0.842559f, +0.801109f, -0.047761f, +0.573511f, -0.102341f, +0.205083f, -0.217695f, +0.159788f, +0.205831f, +0.607341f }, 0.3674f, 0.00f },
    { { -0.484248f, +0.691414f, -0.322690f, +0.227079f, -0.233784f, +0.252635f, -0.062185f, +0.223778f, +0.232033f, +0.602171f }, 0.6885f, 0.00f },
    { { -0.423407f, +0.654132f, -0.374346f, +0.090975f, -0.321026f, +0.173958f, -0.049908f, +0.240309f, +0.272211f, +0.607341f }, 0.7041f, 0.00f },
    { { +0.012682f, +0.496645f, -0.525850f, -0.162205f, -0.506368f, -0.118405f, -0.107917f, +0.351755f, +0.402477f, +0.598749f }, 0.7203f, 0.00f },
    { { -0.360285f, +0.629996f, -0.452220f, -0.060514f, -0.435185f, +0.108861f, -0.067372f, +0.276766f, +0.299130f, +0.605612f }, 0.7035f, 0.00f },
    { { -0.941938f, +0.883175f, -0.099500f, +0.484200f, -0.300665f, +0.026508f, -0.298874f, +0.137135f, +0.208343f, +0.614303f }, 0.1821f, 0.00f },
    { { -0.965169f, +0.831245f, -0.302240f, +0.377115f, -0.328860f, +0.108169f, -0.273075f, +0.161821f, +0.195823f, +0.617814f }, 0.1734f, 0.00f },
    { { -0.769789f, +0.890981f, -0.782299f, +0.243419f, +0.006979f, +0.413751f, -0.170530f, +0.087099f, +0.170319f, +0.614303f }, 0.2225f, 0.00f },
    { { -0.793401f, +0.613535f, -0.214561f, +0.460714f, -0.137690f, +0.161723f, -0.169777f, +0.169565f, +0.213216f, +0.600457f }, 0.6097f, 0.00f },
    { { -0.970654f, +0.747833f, -0.367638f, +0.313527f, -0.200328f, +0.207850f, -0.129051f, +0.160839f, +0.116827f, +0.520722f }, 0.1638f, 0.00f },
    { { -0.904588f, +0.395841f, -0.429682f, +0.170823f, -0.200895f, +0.262271f, -0.035663f, +0.224530f, +0.170107f, +0.514820f }, 0.4318f, 0.00f },
    { { -0.906518f, +0.369572f, -0.160668f, +0.489623f, -0.133844f, +0.032561f, -0.245561f, +0.146051f, +0.231137f, +0.563971f }, 0.4754f, 0.00f },
    { { -0.845963f, +0.864764f, -0.834759f, +0.244713f, +0.041372f, +0.411122f, -0.193628f, +0.052422f, +0.132189f, +0.590279f }, 0.1735f, 0.00f },
    { { +0.762048f, +0.526114f, -0.374020f, -0.233651f, -0.125241f, +0.102817f, -0.049942f, -0.098248f, +0.053568f, +0.307371f }, 0.7661f, 0.90f },
    { { -0.052488f, +0.552516f, -0.091497f, +0.090149f, -0.352488f, -0.032853f, -0.194120f, -0.025768f, +0.007922f, +0.401782f }, 1.2601f, 0.85f },
    { { -0.446356f, +0.116419f, -0.190007f, +0.187983f, -0.134639f, +0.122058f, -0.052161f, +0.047204f, -0.017037f, +0.220856f }, 1.3282f, 0.95f },
    { { -0.253596f, -0.249963f, -0.452875f, +0.047592f, -0.126660f, +0.099075f, -0.067482f, +0.060128f, +0.217850f, +0.498934f }, 1.6125f, 0.45f },
    { { -0.932868f, +0.582446f, -0.613290f, +0.436068f, -0.300916f, +0.206445f, -0.293567f, +0.171101f, +0.241780f, +0.718533f }, 0.2114f, 0.00f },
    { { -0.622450f, +0.242382f, -0.667142f, +0.135145f, -0.346770f, +0.140470f, -0.292022f, +0.222794f, +0.349857f, +0.720583f }, 0.5758f, 0.00f }
};

typedef struct {
    const char *name;
    uint8_t len;
    uint8_t ph[8];
} fl_lpc_word_t;

static const fl_lpc_word_t FL_LPC_WORDS[FL_LPC_WORD_N] = {
    { "VOWEL-A", 4, { FL_PH_AA,  FL_PH_AH,   FL_PH_AA,  FL_PH_OW,   0, 0, 0, 0 } },
    { "AEIOU",   6, { FL_PH_AA,  FL_PH_EH,   FL_PH_IY,  FL_PH_OW,   FL_PH_UW, FL_PH_AA, 0, 0 } },
    { "SYNTH",   6, { FL_PH_SS,  FL_PH_IH,   FL_PH_NN,  FL_PH_FF,   FL_PH_IH, FL_PH_NN, 0, 0 } },
    { "ROBOT",   6, { FL_PH_RR,  FL_PH_OW,   FL_PH_MM,  FL_PH_OW,   FL_PH_FF, FL_PH_OW, 0, 0 } },
    { "SPEAK",   5, { FL_PH_SS,  FL_PH_FF,   FL_PH_IY,  FL_PH_IH,   FL_PH_IY, 0, 0, 0 } },
    { "SPELL",   5, { FL_PH_SS,  FL_PH_FF,   FL_PH_EH,  FL_PH_LL,   FL_PH_LL, 0, 0, 0 } },
    { "FELUCCA", 7, { FL_PH_FF,  FL_PH_EH,   FL_PH_LL,  FL_PH_UW,   FL_PH_AA, FL_PH_AH, FL_PH_AA, 0 } },
    { "CYBER",   6, { FL_PH_SS,  FL_PH_AA,   FL_PH_IY,  FL_PH_MM,   FL_PH_ER, FL_PH_RR, 0, 0 } },
    { "TECHNO",  6, { FL_PH_FF,  FL_PH_EH,   FL_PH_NN,  FL_PH_OW,   FL_PH_AA, FL_PH_OW, 0, 0 } },
    { "THROAT",  4, { FL_PH_THU, FL_PH_THU2, FL_PH_THU, FL_PH_UW,   0, 0, 0, 0 } },
    { "ALIEN",   6, { FL_PH_AE,  FL_PH_LL,   FL_PH_IY,  FL_PH_EH,   FL_PH_NN, FL_PH_ZZ, 0, 0 } },
    { "BEATBOX", 8, { FL_PH_MM,  FL_PH_IY,   FL_PH_FF,  FL_PH_MM,   FL_PH_OW, FL_PH_SH, FL_PH_SS, FL_PH_AA } },
    { "DRONE",   4, { FL_PH_NN,  FL_PH_RR,   FL_PH_OW,  FL_PH_MM,   0, 0, 0, 0 } },
    { "GHOST",   5, { FL_PH_UW,  FL_PH_OW,   FL_PH_SH,  FL_PH_FF,   FL_PH_UW, 0, 0, 0 } },
    { "FUNK",    5, { FL_PH_FF,  FL_PH_AA,   FL_PH_UW,  FL_PH_AE,   FL_PH_NN, 0, 0, 0 } },
    { "ZAP-BND", 6, { FL_PH_ZZ,  FL_PH_IY,   FL_PH_SH,  FL_PH_THU2, FL_PH_FF, FL_PH_AA, 0, 0 } }
};

typedef struct {
    float           b[FL_LPC_ORDER + 1u];
    float           dly[FL_LPC_DLY_LEN];
    uint16_t        lfsr;
    uint8_t         wp;
    uint8_t         inited;
    float           exc_ph;
    float           lpc_acc;
    float           y_prev, y_curr;
    float           word_pos;
    float           bend_lfo, bend_hold;
    float           sh_last;
    float           rms_env;
    float           ap_side;
    float           dc_xl, dc_yl, dc_xr, dc_yr;
    float           adaa_l_x1, adaa_l_F1, adaa_r_x1, adaa_r_F1;
    fl_tpt_smooth_t sm_bend, sm_formant, sm_unv, sm_buzz;
} fl_lpc_bend_vst_t;

static inline float fl_lpc_flushf(float x)
{
    if (!(x >= -16.0f && x <= 16.0f)) return 0.0f;
    return flm_flush(x);
}

static inline uint16_t fl_lpc_lfsr_step(uint16_t *st)
{
    uint16_t x = *st ? *st : 0xACE1u;
    uint16_t bit = (uint16_t)(((x >> 0) ^ (x >> 2) ^ (x >> 3) ^ (x >> 5)) & 1u);
    x = (uint16_t)((x >> 1) | (bit << 15));
    *st = x;
    return x;
}

static inline void fl_lpc_note_on(fl_lpc_bend_vst_t *vs, const int16_t p[8], uint32_t voice_idx, uint16_t seed_mix)
{
    memset(vs, 0, sizeof(*vs));
    vs->lfsr = (uint16_t)(0x4C50u ^ seed_mix);
    if (vs->lfsr == 0u) vs->lfsr = 0xACE1u;
    vs->exc_ph = (float)(voice_idx & 7u) * 0.125f;
    vs->rms_env = 0.08f;
    vs->inited = 1u;
    fl_tpt_smooth_snap(&vs->sm_bend,    (float)flm_clampi(p[2], 0, 127) * (1.0f / 127.0f));
    fl_tpt_smooth_snap(&vs->sm_formant, (float)flm_clampi(p[3], -64, 63) * (1.0f / 63.0f));
    fl_tpt_smooth_snap(&vs->sm_unv,     (float)flm_clampi(p[4], 0, 127) * (1.0f / 127.0f));
    fl_tpt_smooth_snap(&vs->sm_buzz,    (float)flm_clampi(p[5], 0, 127) * (1.0f / 127.0f));
}

static inline void fl_lpc_render_f32(
    fl_lpc_bend_vst_t *vs, const int16_t p[8], float fs, uint32_t voice_idx,
    float dt_fs, float shape_mod, float cut_mod, uint8_t is_mono,
    float amp0, float amp1, float voice_fs_scale, float *out_l, float *out_r, uint32_t n)
{
    if (!vs || !out_l || !out_r || n == 0u) return;

    float inv_fs = 1.0f / fs;
    uint32_t word_idx = (uint32_t)flm_clampi(p[0], 0, (int32_t)FL_LPC_WORD_N - 1);
    const fl_lpc_word_t *wd = &FL_LPC_WORDS[word_idx];
    float speed01  = (float)flm_clampi(p[1], 0, 127) * (1.0f / 127.0f);
    float bend_tgt = flm_clampf((float)flm_clampi(p[2], 0, 127) * (1.0f / 127.0f) + shape_mod * 0.4f, 0.0f, 1.0f);
    float frm_tgt  = flm_clampf((float)flm_clampi(p[3], -64, 63) * (1.0f / 63.0f) + cut_mod * 0.8f, -1.0f, 1.0f);
    float unv_tgt  = flm_clampf((float)flm_clampi(p[4], 0, 127) * (1.0f / 127.0f), 0.0f, 1.0f);
    float buzz_tgt = flm_clampf((float)flm_clampi(p[5], 0, 127) * (1.0f / 127.0f), 0.0f, 1.0f);
    float bitgl01  = (float)flm_clampi(p[6], 0, 127) * (1.0f / 127.0f);
    float space01  = is_mono ? 0.0f : ((float)flm_clampi(p[7], 0, 127) * (1.0f / 127.0f));

    float f0_hz = flm_clampf(dt_fs, 1e-5f, 0.42f) * fs;
    float g_sm = fl_tpt_smooth_G(75.0f, fs);
    float d_amp = (amp1 - amp0) / (float)n;
    float vfs_scale = voice_fs_scale * 0.225f;
    float word_hz = (speed01 < 0.02f) ? 0.0f : (0.55f + 7.20f * speed01 * speed01);
    float pan_sgn = (voice_idx & 1u) ? 1.0f : -1.0f;

    for (uint32_t i = 0u; i < n; i++) {
        float bend_cur = fl_tpt_smooth_step(&vs->sm_bend,    bend_tgt, g_sm);
        float frm_cur  = fl_tpt_smooth_step(&vs->sm_formant, frm_tgt,  g_sm);
        float unv_cur  = fl_tpt_smooth_step(&vs->sm_unv,     unv_tgt,  g_sm);
        float buzz_cur = fl_tpt_smooth_step(&vs->sm_buzz,    buzz_tgt, g_sm);

        vs->word_pos += word_hz * inv_fs;
        while (vs->word_pos >= (float)wd->len) vs->word_pos -= (float)wd->len;

        vs->bend_lfo += (3.8f + 18.0f * bend_cur) * inv_fs;
        if (vs->bend_lfo >= 1.0f) vs->bend_lfo -= 1.0f;
        float sag_wave = flm_sin_turns(vs->bend_lfo);

        uint32_t idx0 = (uint32_t)flm_floorf(vs->word_pos) % wd->len;
        uint32_t idx1 = (idx0 + 1u) % wd->len;
        float frac_ph = vs->word_pos - flm_floorf(vs->word_pos);

        if (bend_cur > 0.18f && sag_wave > 0.35f) {
            uint32_t xor_m = (uint32_t)(bend_cur * 5.0f);
            idx0 = (idx0 ^ xor_m) % wd->len;
            idx1 = (idx1 ^ xor_m) % wd->len;
        }
        if (bitgl01 > 0.60f || bend_cur > 0.55f) frac_ph = (frac_ph < 0.5f) ? 0.0f : 1.0f;

        const fl_lpc_phoneme_t *ph0 = &FL_LPC_PHONEMES[wd->ph[idx0]];
        const fl_lpc_phoneme_t *ph1 = &FL_LPC_PHONEMES[wd->ph[idx1]];

        float sag_mul = 1.0f - bend_cur * 0.24f * (sag_wave > 0.45f ? (sag_wave - 0.45f) * 1.8f : 0.0f);
        float rate_lpc = flm_clampf(11025.0f * flm_exp2f(frm_cur * (9.0f / 12.0f)) * sag_mul, f0_hz * 2.30f, 24000.0f);

        vs->lpc_acc += rate_lpc * inv_fs;
        if (vs->lpc_acc >= 1.0f) {
            vs->lpc_acc -= 1.0f;
            if (vs->lpc_acc >= 1.0f) vs->lpc_acc = 0.0f;

            float dt_exc = flm_clampf((f0_hz * sag_mul) / rate_lpc, 0.0005f, 0.44f);
            vs->exc_ph += dt_exc;
            if (vs->exc_ph >= 1.0f) vs->exc_ph -= flm_floorf(vs->exc_ph);

            float ph = vs->exc_ph;
            float glot = (ph < 0.48f) ? flm_sin_turns(ph * (1.0f / 0.48f) * 0.5f) : 0.0f;
            glot = glot * glot - 0.24f;
            float chirp_w = (ph < 0.36f) ? flm_sin_turns(ph * (1.0f / 0.36f) * 0.5f) : 0.0f;
            float chirp = chirp_w * flm_cosf(FLM_TAU * ph * (2.5f - 1.5f * dt_exc)) * 1.35f;
            float buzz = 0.55f * (1.0f - 2.0f * ph) + 0.45f * ((ph < 0.32f) ? 0.68f : -0.32f);
            float voiced_exc = (buzz_cur <= 0.5f)
                ? (glot + (buzz_cur * 2.0f) * (chirp - glot))
                : (chirp + ((buzz_cur - 0.5f) * 2.0f) * (buzz - chirp));

            uint16_t lf = fl_lpc_lfsr_step(&vs->lfsr);
            float nz = ((float)(lf & 0x3FFu) * (1.0f / 512.0f) - 1.0f) * 0.42f;
            float ph_unv = ph0->unvoiced + frac_ph * (ph1->unvoiced - ph0->unvoiced);
            float unv_mix = flm_clampf(ph_unv * 0.45f + unv_cur * 0.75f, 0.0f, 0.85f);
            float exc = (1.0f - unv_mix) * voiced_exc + unv_mix * nz;

            float ph_gain = ph0->gain + frac_ph * (ph1->gain - ph0->gain);
            if (ph_unv > 0.35f) ph_gain *= 0.45f;
            float f_lat = exc * ph_gain;

            for (uint32_t j = FL_LPC_ORDER; j > 0u; j--) {
                uint32_t m_idx = j - 1u;
                float km = ph0->k[m_idx] + frac_ph * (ph1->k[m_idx] - ph0->k[m_idx]);
                if (bend_cur > 0.005f) {
                    float alt = (m_idx & 1u) ? -1.0f : 1.0f;
                    km += bend_cur * (0.34f * (km * km - 0.35f) + 0.24f * alt * sag_wave);
                    if (bend_cur > 0.35f) {
                        float q = 4.0f + 12.0f * (1.0f - bend_cur);
                        km = flm_floorf(km * q + 0.5f) / q;
                    }
                }
                km = flm_clampf(km, -0.992f, 0.992f);
                f_lat = flm_clampf(f_lat - km * vs->b[m_idx], -12.0f, 12.0f);
                vs->b[m_idx + 1u] = flm_clampf(vs->b[m_idx] + km * f_lat, -12.0f, 12.0f);
            }
            vs->b[0] = f_lat;
            vs->y_prev = vs->y_curr;
            vs->y_curr = f_lat;
        }

        float sig = vs->y_prev + vs->lpc_acc * (vs->y_curr - vs->y_prev);
        if (bitgl01 > 0.02f) {
            float levels = 256.0f * flm_exp2f(-bitgl01 * 5.2f);
            sig = flm_floorf(sig * levels + 0.5f) / levels;
            if (bitgl01 > 0.55f) {
                uint32_t mask = ((uint32_t)(bitgl01 * 12.0f)) & 7u;
                if ((i & mask) == 0u) vs->sh_last = sig;
                else sig = vs->sh_last;
            }
        }

        vs->rms_env += 0.00085f * (sig * sig - vs->rms_env);
        float rms_cur = flm_sqrtf(vs->rms_env > 1e-6f ? vs->rms_env : 1e-6f);
        float y_mid = sig * flm_clampf(0.55f / (0.11f + rms_cur), 0.70f, 2.20f);

        vs->dly[vs->wp] = y_mid;
        uint8_t rp = (uint8_t)((vs->wp + FL_LPC_DLY_LEN - (11u + (voice_idx & 7u) * 2u)) & (FL_LPC_DLY_LEN - 1u));
        float dly_tap = vs->dly[rp];
        vs->wp = (uint8_t)((vs->wp + 1u) & (FL_LPC_DLY_LEN - 1u));

        float ap_in = dly_tap * 0.65f;
        float ap_out = -0.50f * ap_in + vs->ap_side;
        vs->ap_side = ap_in + 0.50f * ap_out;
        float y_side = ap_out * space01 * 0.55f * pan_sgn;

        float in_l = y_mid + y_side, in_r = y_mid - y_side;
        float dcl = in_l - vs->dc_xl + 0.9960f * vs->dc_yl; vs->dc_xl = in_l; vs->dc_yl = dcl;
        float dcr = in_r - vs->dc_xr + 0.9960f * vs->dc_yr; vs->dc_xr = in_r; vs->dc_yr = dcr;

        float sat_l = flm_tanh_adaa1(dcl * 2.55f, &vs->adaa_l_x1, &vs->adaa_l_F1);
        float sat_r = flm_tanh_adaa1(dcr * 2.55f, &vs->adaa_r_x1, &vs->adaa_r_F1);
        float g_voice = (amp0 + d_amp * (float)i) * vfs_scale;
        out_l[i] += flm_clampf(sat_l * g_voice, -0.50f, 0.50f);
        out_r[i] += flm_clampf(sat_r * g_voice, -0.50f, 0.50f);
    }

    for (uint32_t j = 0u; j <= FL_LPC_ORDER; j++) vs->b[j] = fl_lpc_flushf(vs->b[j]);
    vs->y_prev = fl_lpc_flushf(vs->y_prev); vs->y_curr = fl_lpc_flushf(vs->y_curr);
    vs->rms_env = fl_lpc_flushf(vs->rms_env); vs->ap_side = fl_lpc_flushf(vs->ap_side);
    vs->dc_xl = fl_lpc_flushf(vs->dc_xl); vs->dc_yl = fl_lpc_flushf(vs->dc_yl);
    vs->dc_xr = fl_lpc_flushf(vs->dc_xr); vs->dc_yr = fl_lpc_flushf(vs->dc_yr);
}

#ifdef __cplusplus
}
#endif

#endif /* FL_ORIG_LPC_BEND_KERNEL_H */
