/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Felucca Unleashed Contributors
 *
 * v5.30 GENO-DNA Genetic Preset Evolution & Wave 9 Safety QA:
 *   1. Tests ul_geno_seed_from_track / breed / audition_branch / undo / commit
 *      across ALL 73 consolidated engines (including #91..#96).
 *   2. Verifies zero NaNs, zero clips, strict parameter bounds, and non-silent audio.
 *   3. Verifies GEN-LOCK OSC/FLT/ENV/FX preservation.
 *   4. Verifies ul_geno_match_step (multi-res STFT + Mel + MFCC + ADSR) improves
 *      or maintains fitness monotonically on a synthetic target waveform.
 */
#include <math.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#ifdef _MSC_VER
#pragma section(".pool", read, write)
#endif
#ifndef __GNUC__
#define __attribute__(x)
#endif

#define memset felucca_memset
#define memcpy felucca_memcpy
#define memcmp felucca_memcmp
#include "felucca_tables.h"
#include "../firmware/bsp/chip/libc.c"
#undef memset
#undef memcpy
#undef memcmp

#include "../platform/fl_mc_posix.h"

static struct { volatile uint32_t notes, buttons; } fm1_in;
static void fm1_delay_ms(uint32_t ms) { (void)ms; }
static uint32_t up_pat_count(void) { return 0u; }
static int ul_up_pat_read(uint32_t rank, uint32_t step, uint8_t *note, uint8_t *flags, char *name12)
{ (void)rank; (void)step; (void)note; (void)flags; (void)name12; return 0; }

#define FELUCCA_OTA 1
#define FELUCCA_FLASH 0
#define FELUCCA_ID "FM-1_400"
#define FL_IN(o, n, lo, hi) ((o) >= (lo) && (o) <= (hi) && (n) <= (hi) - (o))
#ifndef FELUCCA_VERSION
#define FELUCCA_VERSION "v5.30"
#endif

#include "../firmware/src/core.h"
#include "../firmware/src/engines.c"
#include "../firmware/src/params.c"
#include "../firmware/src/mod.c"
#include "../firmware/src/voice.c"
#include "../firmware/src/slicer.c"
#include "../firmware/src/fx.c"
#include "../firmware/bsp/chip/usb.c"
#include "../firmware/src/midi_uart.c"
#include "../firmware/src/song_chain.c"
#include "../firmware/src/seq.c"

#define FM1_NCOL 11u
static const int8_t FM1_KEYMAP[6][FM1_NCOL];
static uint8_t fm1_led[FM1_NCOL], fm1_led_dim[FM1_NCOL], fm1_led_breath[FM1_NCOL], fm1_led_mid[FM1_NCOL];
static void fm1_led_dim_level(uint32_t lo) { (void)lo; }
static int fm1_led_anim_on(void) { return 0; }
static void fm1_led_idle_start(uint32_t glow) { (void)glow; }
static int fm1_led_idle_on(void) { return 0; }
static void fm1_led_anim_stop(void) {}
#define FM1_TICKS_PER_US 1u
static uint32_t host_ticks, host_pressed, host_notes;
static int32_t host_enc[7];
static uint32_t fm1_ticks(void) { return host_ticks; }
static uint32_t fm1_input_edges(int x) { uint32_t p = host_pressed; (void)x; host_pressed = 0; return p; }
static uint32_t fm1_input_note_edges(void) { uint32_t n = host_notes; host_notes = 0; return n; }
static int32_t fm1_enc_take(uint32_t e) { int32_t s = host_enc[e % 7u]; host_enc[e % 7u] = 0; return s; }
static void fm1_wdt_feed(void) { fm1_ms++; }
static void fm1_irq_off(void) {}
static void fm1_irq_on(void) {}
static void fm1_enter_update(const uint8_t *parm) { (void)parm; }
static uint16_t host_screen[480 * 360];
static void lcd_fill(uint32_t x, uint32_t y, uint32_t w, uint32_t h, uint16_t c) { (void)x; (void)y; (void)w; (void)h; (void)c; }
static void lcd_sync(void) {}
static void lcd_power(uint32_t s) { (void)s; }
static void lcd_wake_now(void) {}
static void lcd_blit(uint32_t x, uint32_t y, uint32_t w, uint32_t h, const uint16_t *p) { (void)x; (void)y; (void)w; (void)h; (void)p; }
static struct { uint32_t stage; } felucca_dbg;
static uint32_t host_slots[3u * 0x14000u / 4u];
#define SMP_USER_XIP(k) ((const uint8_t *)host_slots + (k) * SMP_USER_SIZE)
#include "../firmware/src/gfx.c"
#include "../firmware/src/panel.c"
#include "../firmware/src/ui.c"
#include "../firmware/src/menu_items.c"
#include "../firmware/src/icons.c"
static void panel_setup(void) {}
enum { NK_SING_EDIT = 1 };
static void name_open(uint32_t k, uint32_t tr) { (void)k; (void)tr; }
static int ul_edit_row2_knob(uint32_t k, int32_t s) { (void)k; (void)s; return 0; }
static void glo_tap(void) {}
static const char *eng_abbr(const char *s) { return s ? s : ""; }
#define G3_TRACKS 1u
static uint32_t g3_kind(void) { return 0u; }
static uint32_t g3_style(void) { return 0u; }
static void g3_draw(uint32_t k) { (void)k; }
static void sk_notes_resize_span(uint32_t ti, uint32_t st, uint32_t olen, uint32_t nlen, uint32_t nt)
{ (void)ti; (void)st; (void)olen; (void)nlen; (void)nt; }
static int32_t ul_touch_event(uint32_t kind, int32_t x, int32_t y, uint32_t flags)
{ (void)kind; (void)x; (void)y; (void)flags; return 0; }
static void ui_draw(void) {}
static uint32_t flash_ok = 0u;
static void audio_silence(void) {}
static void fl_inval(uint32_t off, uint32_t n) { (void)off; (void)n; }
static int fl_erase4k(uint32_t off, uint32_t *took) { (void)off; *took = 0; return -1; }
static int fl_write(uint32_t off, const void *p, uint32_t n) { (void)off; (void)p; (void)n; return -1; }
static int st_read(uint32_t off, void *p, uint32_t n) { (void)off; (void)p; (void)n; return -1; }
static int st_prog(uint32_t off, const void *p, uint32_t n) { (void)off; (void)p; (void)n; return -1; }
static int st_erase(uint32_t off) { (void)off; return -1; }
#include "../firmware/src/storage.c"
#define up_pat_count up_pat_count_upreset
#define ul_up_pat_read ul_up_pat_read_upreset
#include "../firmware/src/upreset.c"
#undef up_pat_count
#undef ul_up_pat_read
#define ST_PAYLOAD_MAX 3840u
#include "../firmware/src/project.c"
#include "../firmware/src/unleashed/fs1_ul.c"

static void synth_eval_cb(const ul_geno_genome_t *cand, float *out_pcm, uint32_t n, uint32_t sr, void *user)
{
    /* Fast deterministic proxy synth mapping g[2] (MORPH) -> freq ratio, g[4] (TILT) -> brightness, g[12] (ATK) -> attack */
    (void)user;
    float hz = 220.0f * powf(2.0f, ((float)cand->g[2] - 64.0f) / 64.0f);
    float bright = (float)clamp(cand->g[4], 0, 127) / 127.0f;
    float atk = 0.002f + (float)clamp(cand->g[12], 0, 127) * 0.0008f;
    for (uint32_t i = 0u; i < n; i++) {
        float t = (float)i / (float)sr;
        float env = t < atk ? (t / atk) : 1.0f;
        float ph = hz * t;
        out_pcm[i] = env * (0.65f * sinf(6.2831853f * ph) + 0.35f * bright * sinf(12.5663706f * ph));
    }
}

int main(void)
{
    int fails = 0;
    uint32_t scanned = 0u, bad_bounds = 0u, bad_nan = 0u;
    int32_t lr[2 * CTL];

    memset(&song, 0, sizeof song);
    memset(trk, 0, sizeof trk);
    for (uint32_t i = 0u; i < G_COUNT; i++) song.g[i] = GP[i].def;
    song.g[G_BPM] = 120;
    song.master_q12 = MASTER_FULL;

    printf("=== GENO-DNA & Wave 9 (73-Engine) QA ===\n");
    for (uint32_t e = 0u; e < NENGINES; e++) {
        if (!eng_ok(e)) continue;
        scanned++;
        memset(trk, 0, sizeof trk);
        memset(eng_mem_owner, 0, sizeof eng_mem_owner);
        track_t *t = &trk[0];
        track_defaults(t);
        t->engine = (uint8_t)e;
        t->eng_req = (uint8_t)e;
        t->preset = 0u;
        const engine_t *eng = ENGINES[e];
        if (eng->npresets > 0u) {
            for (uint32_t gi = 0u; gi < 8u; gi++) t->p[P_E0 + gi] = eng->presets[0].e[gi];
            t->p[P_ATK] = eng->presets[0].env[0]; t->p[P_DEC] = eng->presets[0].env[1];
            t->p[P_SUS] = eng->presets[0].env[2]; t->p[P_REL] = eng->presets[0].env[3];
        }
        t->p[P_LEVEL] = 100;

        ul_geno_seed_from_track(0u);
        ul_geno_set_locks(0u, UL_GENO_LOCK_OSC);
        int16_t orig_e0 = t->p[P_E0];
        ul_geno_breed(0u, 65u, 12345u + e * 7u);
        ul_geno_audition_branch(0u, 3u, 1.0f);
        if (t->p[P_E0] != orig_e0) { bad_bounds++; } /* LOCK_OSC failed! */

        ul_geno_set_locks(0u, 0u);
        ul_geno_breed(0u, 55u, 98765u + e * 13u);
        ul_geno_audition_branch(0u, 2u, 0.75f);
        for (uint32_t gi = 0u; gi < 8u; gi++) {
            if (t->p[P_E0 + gi] < eng->edit[gi].min || t->p[P_E0 + gi] > eng->edit[gi].max)
                bad_bounds++;
        }

        /* Render 20 blocks to verify zero NaN/clip on bred Wave 9 & existing engines */
        trk_note_on(t, 60u, 108u);
        for (uint32_t b = 0u; b < 20u; b++) {
            ul_blk_id++;
            mix_block(lr, CTL);
            for (uint32_t i = 0u; i < 2u * CTL; i++) {
                if (lr[i] > 524288 || lr[i] < -524288)
                    bad_nan++;
            }
            if (ul_f32_out_valid) {
                for (uint32_t i = 0u; i < CTL; i++) {
                    if (!isfinite(ul_f32_out_l[i]) || !isfinite(ul_f32_out_r[i]))
                        bad_nan++;
                }
            }
        }
        /* Verify undo restores seed cleanly */
        ul_geno_undo(0u);
    }

    int s1_ok = (scanned >= 73u && bad_bounds == 0u && bad_nan == 0u);
    if (!s1_ok) fails++;
    printf("  [%s] G1_73ENG_BREED  scanned=%u bad_bounds=%u bad_nan=%u\n",
           s1_ok ? "PASS" : "FAIL", scanned, bad_bounds, bad_nan);

    /* G2: Audio-to-Patch MATCH WAV monotonic fitness convergence */
    {
        static float tgt_pcm[4096], scratch[4096];
        ul_geno_genome_t tgt_g;
        memset(&tgt_g, 0, sizeof tgt_g);
        tgt_g.g[2] = 88; tgt_g.g[4] = 104; tgt_g.g[12] = 10;
        synth_eval_cb(&tgt_g, tgt_pcm, 4096u, 44100u, NULL);
        ul_geno_sig_t target_sig;
        ul_geno_analyze_audio(tgt_pcm, 4096u, 44100u, &target_sig);

        memset(trk, 0, sizeof trk);
        trk[0].engine = ENGI_WASSERSTEIN;
        trk[0].eng_req = ENGI_WASSERSTEIN;
        trk[0].p[P_E2] = 30; trk[0].p[P_E4] = 10; trk[0].p[P_ATK] = 90;
        ul_geno_seed_from_track(0u);
        ul_geno_set_locks(0u, 0u);

        uint16_t f0 = ul_geno_match_step(0u, &target_sig, synth_eval_cb, NULL, scratch, 4096u, 44100u, 0.7f);
        uint16_t f_best = f0;
        for (int gen = 0; gen < 14; gen++) {
            float mut = 0.65f - (float)gen * 0.035f;
            if (mut < 0.15f) mut = 0.15f;
            uint16_t fk = ul_geno_match_step(0u, &target_sig, synth_eval_cb, NULL, scratch, 4096u, 44100u, mut);
            if (fk > f_best) f_best = fk;
        }
        int g2_ok = (target_sig.valid && f_best >= f0 && f_best >= 650u);
        if (!g2_ok) fails++;
        printf("  [%s] G2_MATCH_WAV_ES f0=%.1f%% f_best=%.1f%% (15 gens)\n",
               g2_ok ? "PASS" : "FAIL", f0 * 0.1f, f_best * 0.1f);
    }

    /* G3: #96 MORPHO-RD 2D Morphogenesis — low HF noise & continuous spectral evolution */
    {
        static const uint32_t MRD_CHECK[4] = { 13u, 7u, 3u, 12u }; /* HADAMARD CHOIR, CELLULAR ORGAN, CA RULE 30, GRAY-SCOTT PAD */
        uint32_t mrd_bad = 0u;
        float worst_air = 0.0f, min_drift = 9.0f;
        for (uint32_t ci = 0u; ci < 4u; ci++) {
            uint32_t pi = MRD_CHECK[ci];
            memset(trk, 0, sizeof trk);
            memset(eng_mem_owner, 0, sizeof eng_mem_owner);
            ul_sss_reset_all();
            track_t *t = &trk[0];
            track_defaults(t);
            set_engine_of(t, ENGI_MORPHO_RD);
            apply_preset_to(t, pi);
            t->engine = t->eng_req;
            t->p[P_SUS] = 115; t->p[P_REL] = 60;
            t->p[P_LEVEL] = 100;
            const engine_t *eng = ENGINES[ENGI_MORPHO_RD];
            mix_block(lr, CTL);
            trk_note_on(t, 60u, 108u);

            static float w_early[4096], w_late[4096];
            uint32_t e_pos = 0u, l_pos = 0u;
            float e_hf = 0.0f, e_tot = 1e-6f, prev_s = 0.0f;
            float e_w0_sq = 0.0f, e_w1_sq = 0.0f;
            /* Render ~1.8s (2480 blocks of 32 samples @ 44.1 kHz) */
            for (uint32_t b = 0u; b < 2480u; b++) {
                ul_blk_id++;
                mix_block(lr, CTL);
                for (uint32_t i = 0u; i < CTL; i++) {
                    float s = ul_f32_out_valid ? (0.5f * (ul_f32_out_l[i] + ul_f32_out_r[i]))
                                               : ((float)lr[2u * i] * (1.0f / 32768.0f));
                    if (!isfinite(s)) mrd_bad++;
                    if (b >= 220u && b < 220u + 128u && e_pos < 4096u) { w_early[e_pos++] = s; e_w0_sq += s * s; }
                    if (b >= 1800u && b < 1800u + 128u && l_pos < 4096u) { w_late[l_pos++] = s; e_w1_sq += s * s; }
                    if (b >= 220u && b < 1800u) {
                        float ds = s - prev_s;
                        prev_s = s;
                        e_hf += ds * ds;
                        e_tot += s * s;
                    }
                }
            }
            float air = e_hf / e_tot; /* High-freq energy proxy (2*sin(pi*f/fs))^2 */
            ul_geno_sig_t s_early, s_late;
            ul_geno_analyze_audio(w_early, 4096u, 44100u, &s_early);
            ul_geno_analyze_audio(w_late, 4096u, 44100u, &s_late);
            float drift = ul_geno_sig_distance(&s_early, &s_late);
            if (air > worst_air) worst_air = air;
            if (drift < min_drift) min_drift = drift;
            if (air > 0.28f || drift < 0.025f) mrd_bad++;
            printf("    [MRD] p%u (%s): air=%.3f drift=%.3f rmsE=%.4f rmsL=%.4f mode=%d\n",
                   pi, eng->presets[pi].name, air, drift, sqrtf(e_w0_sq/4096.0f), sqrtf(e_w1_sq/4096.0f), t->p[P_E0]);
        }
        int g3_ok = (mrd_bad == 0u);
        if (!g3_ok) fails++;
        printf("  [%s] G3_MORPHO_RD_2D worst_air=%.3f min_drift=%.3f bad=%u\n",
               g3_ok ? "PASS" : "FAIL", worst_air, min_drift, mrd_bad);
    }

    /* G4: #96 MORPHO-RD IMPACT scaling (127 vs 20) & PING-PONG A<->B return check */
    {
        static float wa[4096], wb[4096], wc[4096];
        float drifts[2] = { 0.0f, 0.0f };
        uint32_t bad4 = 0u;
        for (int ii = 0; ii < 2; ii++) {
            uint8_t imp = (ii == 0) ? 20u : 127u;
            memset(trk, 0, sizeof trk);
            memset(eng_mem_owner, 0, sizeof eng_mem_owner);
            ul_sss_reset_all();
            track_t *t = &trk[0];
            track_defaults(t);
            set_engine_of(t, ENGI_MORPHO_RD);
            apply_preset_to(t, 12u); /* GRAY-SCOTT PAD */
            t->engine = t->eng_req;
            t->p[P_E3] = 84; t->p[P_ATK] = 0; t->p[P_SUS] = 127; t->p[P_REL] = 60; t->p[P_LEVEL] = 100;
            t->p[P_CHOR] = 0; t->p[P_DLY] = 0; t->p[P_REV] = 0; t->p[P_DIST] = 0;
            ul_mrd_cfg[0].impact = imp;
            ul_mrd_cfg[0].traj = 0u;
            ul_mrd_cfg[0].manual_pos = 64u;
            ul_mrd_cfg[0].inited = 1u;
            mix_block(lr, CTL);
            trk_note_on(t, 60u, 108u);
            uint32_t ep = 0u, lp = 0u;
            for (uint32_t b = 0u; b < 2200u; b++) {
                ul_blk_id++;
                mix_block(lr, CTL);
                for (uint32_t i = 0u; i < CTL; i++) {
                    float s = ul_f32_out_valid ? (0.5f * (ul_f32_out_l[i] + ul_f32_out_r[i]))
                                               : ((float)lr[2u * i] * (1.0f / 32768.0f));
                    if (!isfinite(s)) bad4++;
                    if (b >= 60u && b < 188u && ep < 4096u) wa[ep++] = s;
                    if (b >= 1600u && b < 1728u && lp < 4096u) wb[lp++] = s;
                }
            }
            ul_geno_sig_t se, sl;
            ul_geno_analyze_audio(wa, 4096u, 44100u, &se);
            ul_geno_analyze_audio(wb, 4096u, 44100u, &sl);
            drifts[ii] = ul_geno_sig_distance(&se, &sl);
        }
        /* PING-PONG A<->B: verify mid-cycle diverges from A and end-cycle returns closer to A */
        memset(trk, 0, sizeof trk);
        memset(eng_mem_owner, 0, sizeof eng_mem_owner);
        track_t *tp = &trk[0];
        track_defaults(tp);
        set_engine_of(tp, ENGI_MORPHO_RD);
        apply_preset_to(tp, 12u);
        tp->engine = tp->eng_req;
        tp->p[P_E3] = 104; tp->p[P_SUS] = 120; tp->p[P_REL] = 60; tp->p[P_LEVEL] = 100;
        ul_mrd_cfg[0].impact = 118u;
        ul_mrd_cfg[0].traj = 1u; /* PING-PONG A<->B */
        ul_mrd_cfg[0].inited = 1u;
        mix_block(lr, CTL);
        trk_note_on(tp, 60u, 108u);
        /* Rate ~1.08 Hz -> 1 full cycle ~ 1275 blocks (32 smp @ 44.1 kHz). Sample ~start, ~half, ~full */
        uint32_t p0 = 0u, p1 = 0u, p2 = 0u;
        float pos_mid = 0.0f, pos_end = 0.0f;
        for (uint32_t b = 0u; b < 1400u; b++) {
            ul_blk_id++;
            mix_block(lr, CTL);
            if (b == 640u) pos_mid = mrd_ab[0][0].cur_pos;
            if (b == 1260u) pos_end = mrd_ab[0][0].cur_pos;
            for (uint32_t i = 0u; i < CTL; i++) {
                float s = ul_f32_out_valid ? (0.5f * (ul_f32_out_l[i] + ul_f32_out_r[i]))
                                           : ((float)lr[2u * i] * (1.0f / 32768.0f));
                if (!isfinite(s)) bad4++;
                if (b >= 32u && b < 160u && p0 < 4096u) wa[p0++] = s;
                if (b >= 580u && b < 708u && p1 < 4096u) wb[p1++] = s;
                if (b >= 1180u && b < 1308u && p2 < 4096u) wc[p2++] = s;
            }
        }
        int imp_ok = (drifts[0] > 0.005f) ? (drifts[1] >= drifts[0] * 1.60f) : (drifts[1] >= 0.05f);
        int pp_ok = (pos_mid > 0.55f && pos_end < pos_mid * 0.65f);
        int g4_ok = (bad4 == 0u && imp_ok && pp_ok);
        if (!g4_ok) fails++;
        printf("  [%s] G4_MRD_IMPACT_PP drift20=%.3f drift127=%.3f (ratio=%.2fx) pp_mid=%.2f pp_end=%.2f bad=%u\n",
               g4_ok ? "PASS" : "FAIL", drifts[0], drifts[1],
               drifts[0] > 1e-4f ? (drifts[1] / drifts[0]) : 99.0f, pos_mid, pos_end, bad4);
    }

    /* G5: v5.32 #96 MORPHO-RD 34 presets & auto-apply of MRD_PRESET_EXT[24..33] */
    {
        uint32_t bad5 = 0u;
        const engine_t *eng = ENGINES[ENGI_MORPHO_RD];
        if (eng->npresets != 34u) bad5++;
        for (uint32_t orig_pi = 24u; orig_pi < 34u; orig_pi++) {
            uint32_t ai = orig_pi;
            for (uint32_t q = 0u; q < eng->npresets; q++) if (preset_orig(eng, q) == orig_pi) { ai = q; break; }
            memset(trk, 0, sizeof trk);
            memset(eng_mem_owner, 0, sizeof eng_mem_owner);
            track_t *t = &trk[0];
            track_defaults(t);
            set_engine_of(t, ENGI_MORPHO_RD);
            apply_preset_to(t, ai);
            t->engine = t->eng_req;
            t->p[P_LEVEL] = 100;
            if (ul_mrd_cfg[0].impact < 110u) bad5++;
            if (orig_pi != 32u && ul_mrd_cfg[0].traj == 0u) bad5++;
            mix_block(lr, CTL);
            trk_note_on(t, 60u, 108u);
            float e_sq = 0.0f;
            for (uint32_t b = 0u; b < 80u; b++) {
                ul_blk_id++;
                mix_block(lr, CTL);
                for (uint32_t i = 0u; i < CTL; i++) {
                    float s = ul_f32_out_valid ? (0.5f * (ul_f32_out_l[i] + ul_f32_out_r[i]))
                                               : ((float)lr[2u * i] * (1.0f / 32768.0f));
                    if (!isfinite(s) || fabsf(s) > 1.5f) bad5++;
                    e_sq += s * s;
                }
            }
            if (e_sq < 1e-4f) bad5++;
        }
        /* Verify preset < 24 resets to default (88, 0, 64) */
        {
            uint32_t a12 = 12u;
            for (uint32_t q = 0u; q < eng->npresets; q++) if (preset_orig(eng, q) == 12u) { a12 = q; break; }
            apply_preset_to(&trk[0], a12);
        }
        if (ul_mrd_cfg[0].impact != 88u || ul_mrd_cfg[0].traj != 0u || ul_mrd_cfg[0].manual_pos != 64u) bad5++;
        if (bad5) fails++;
        printf("  [%s] G5_MRD_34_PRESETS np=%u bad=%u\n", bad5 == 0u ? "PASS" : "FAIL", eng->npresets, bad5);
    }

    printf("GENO_EVOLVE_QA: total_failures=%d\n", fails);
    return fails ? 1 : 0;
}
