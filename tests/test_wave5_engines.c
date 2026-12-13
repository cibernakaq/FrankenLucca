/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Felucca Unleashed Contributors
 *
 * Wave 5 Lote 4 End-to-End Core Integration Verification Suite:
 *   - #71 TZFM-LPG, #72 WIND-BOW, #73 TEXTURA inside full Felucca core
 *   - NENGINES == 74, NENG_SHOWN == 58 + FELUCCA_FM4, 7-family tabs, PRESET_CAT, UL_HELP_ENG
 *   - set_engine(), ED_CRV op 112 (sub 1/2/7), ENG_RENDER_F32 -> voice.c -> fx.c -> audio_block_f32
 *   - .f12 project save/load round-trip with #71..#73 across tracks 0..2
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

static struct { volatile uint32_t notes, buttons; } fm1_in;
static void fm1_delay_ms(uint32_t ms) { (void)ms; }
static uint32_t up_pat_count(void) { return 0u; }
static int ul_up_pat_read(uint32_t rank, uint32_t step, uint8_t *note, uint8_t *flags, char *name12)
{
    (void)rank; (void)step; (void)note; (void)flags; (void)name12;
    return 0;
}

#define FELUCCA_OTA 1
#define FELUCCA_FLASH 0
#define FELUCCA_ID "FM-1_900"
#define FL_IN(o, n, lo, hi) ((o) >= (lo) && (o) <= (hi) && (n) <= (hi) - (o))
#ifndef FELUCCA_VERSION
#define FELUCCA_VERSION "v3.00-TEST"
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

/* Minimal HAL stubs for audio.c */
#define FM1_AUDIO_HALF 1u
static uint8_t fm1_audio_pending(void) { return 0u; }
static void fm1_audio_ack_aux(uint8_t p) { (void)p; }
static uint32_t fm1_audio_free_half(void) { return 0u; }
static void fm1_audio_ack_half(void) {}
static void fm1_audio_init(int32_t *buf, uint32_t words, void (*isr)(void), uint32_t prio)
{ (void)buf; (void)words; (void)isr; (void)prio; }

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
static uint32_t fm1_ticks(void) { return host_ticks; }
static uint32_t fm1_input_edges(int x) { uint32_t p = host_pressed; (void)x; host_pressed = 0; return p; }
static uint32_t fm1_input_note_edges(void) { uint32_t n = host_notes; host_notes = 0; return n; }
static int32_t fm1_enc_take(uint32_t e) { (void)e; return 0; }
static void fm1_wdt_feed(void) { fm1_ms++; }
static void fm1_irq_off(void) {}
static void fm1_irq_on(void) {}
static void fm1_enter_update(const uint8_t *parm) { (void)parm; }
static uint32_t audio_us(void) { return 0u; }

#include "../firmware/src/audio.c"

static uint16_t host_screen[480 * 360];
static void lcd_fill(uint32_t x, uint32_t y, uint32_t w, uint32_t h, uint16_t c)
{ (void)x; (void)y; (void)w; (void)h; (void)c; }
static void lcd_sync(void) {}
static void lcd_power(uint32_t s) { (void)s; }
static void lcd_wake_now(void) {}
static void lcd_blit(uint32_t x, uint32_t y, uint32_t w, uint32_t h, const uint16_t *p)
{ (void)x; (void)y; (void)w; (void)h; (void)p; }
static uint32_t host_slots[3u * 0x14000u / 4u];
#define SMP_USER_XIP(k) ((const uint8_t *)host_slots + (k) * SMP_USER_SIZE)
static void trk_init_sound(track_t *t, uint32_t e, uint32_t pi);

#include "../firmware/src/gfx.c"
#include "../firmware/src/panel.c"
#include "../firmware/src/ui.c"
#include "../firmware/src/menu_items.c"
#include "../firmware/src/icons.c"
#define ul_wp_fmt_signed ul_wp_fmt_signed_wavepro
#include "../firmware/src/unleashed/lote18/ul_wave_pro.c"
#undef ul_wp_fmt_signed
#include "../firmware/src/ui_graph.c"
#include "../firmware/src/ui_draw.c"
#include "../firmware/src/ui_menu.c"
#include "../firmware/src/ui_input.c"
#include "../firmware/src/ui_layer.c"

static uint32_t flash_ok = 0u;
static void audio_silence(void) {}
static void fl_inval(uint32_t off, uint32_t n) { (void)off; (void)n; }
static int fl_erase4k(uint32_t off, uint32_t *took) { (void)off; if (took) *took = 0u; return -1; }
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

static void ota_stage_open(uint32_t sz, uint32_t crc) { (void)sz; (void)crc; }
static void ota_stage_write(uint32_t o, const uint8_t *d, uint32_t n) { (void)o; (void)d; (void)n; }
static int ota_stage_close(void) { return 0; }
static int ota_stage_check(uint32_t sz, uint32_t crc) { (void)sz; (void)crc; return 0; }
static void ota_reboot_now(void) {}

#include "../firmware/bsp/chip/ota.c"
#include "../firmware/src/ota_hw.c"
#include "../firmware/src/editor.c"

static void trk_init_sound(track_t *t, uint32_t e, uint32_t pi)
{
    int32_t warm[2 * CTL];
    set_engine_of(t, e);
    apply_preset_to(t, pi);
    t->engine = t->eng_req;
    mix_block(warm, CTL);
}

static int g_pass = 0, g_fail = 0;
static void check(const char *msg, int cond)
{
    if (cond) {
        g_pass++;
    } else {
        g_fail++;
        printf("  [FAIL] %s\n", msg);
    }
}

static void reset_workstation(void)
{
    uint32_t i;
    memset(&song, 0, sizeof song);
    memset(trk, 0, sizeof trk);
    memset(&ui, 0, sizeof ui);
    memset(&undo, 0, sizeof undo);
    memset(&fx, 0, sizeof fx);
    memset(&hl, 0, sizeof hl);
    memset(&eng_mem, 0, sizeof eng_mem);
    memset(&eng_mem_owner, 0, sizeof eng_mem_owner);
    memset(dly_buf, 0, sizeof dly_buf);
    memset(cho_buf, 0, sizeof cho_buf);
    ul_f32_dly_reset();
    ul_f32_cho_reset();
    memset(ul_v_f32_m, 0, sizeof ul_v_f32_m);
    memset(ul_v_f32_sp, 0, sizeof ul_v_f32_sp);
    memset(ul_v_f32_dpan, 0, sizeof ul_v_f32_dpan);
    memset(ul_v_f32_on, 0, sizeof ul_v_f32_on);
    memset(ul_v_f32_dpan_on, 0, sizeof ul_v_f32_dpan_on);
    ul_master_f32_reset_state();
    memset(&ul_ext, 0, sizeof ul_ext);
    memset(&chain, 0, sizeof chain);
    chain_defaults(&chain_config);
    panel_init();
    palette_apply();
    for (i = 0u; i < G_COUNT; i++)
        song.g[i] = GP[i].def;
    song.master_q12 = MASTER_FULL;
    song.g[G_BPM] = 120;
    ul_mc.g13 = 8192;
    ul_duck_gain = 32768;
    fm6_init();
    for (i = 0u; i < NPART; i++)
        track_defaults(&trk[i]);
    mi_w3_bind_fx(&ul_w3_hooks);
    mi_w3_bind_synth(&ul_w3_hooks);
#ifdef UNLEASHED_UL_V220_ENGINES_H
    mi_v220_bind_neural(&ul_v220_neural_hooks);
#endif
    ul_lufs_init(&ul_lufs_master, FS);
}

static uint8_t f12_buf[262144];

int main(void)
{
    uint32_t i;
    printf("=== Wave 5 (#71 TZFM-LPG, #72 WIND-BOW, #73 TEXTURA) Core Integration Test ===\n");
    reset_workstation();

    /* 1. Core Tables, Sizes, Aliases, Families, Preset Cats & Help Cards */
    check("UNLEASHED_NENG == 59 && NENGINES == 74", UNLEASHED_NENG == 59 && NENGINES == 74);
    check("NENG_SHOWN == 58 + FELUCCA_FM4", NENG_SHOWN == (58u + FELUCCA_FM4));
    check("ENGI_TZFM_LPG=71, ENGI_WIND_BOW=72, ENGI_TEXTURA=73",
          ENGI_TZFM_LPG == 71u && ENGI_WIND_BOW == 72u && ENGI_TEXTURA == 73u);
    check("ENGINES[71..73] pointers valid",
          ENGINES[ENGI_TZFM_LPG] == &ENG_TZFM_LPG &&
          ENGINES[ENGI_WIND_BOW] == &ENG_WIND_BOW &&
          ENGINES[ENGI_TEXTURA]  == &ENG_TEXTURA);
    check("ENGINES[71..73].mem <= ENG_MEM_PART",
          ENG_TZFM_LPG.mem <= ENG_MEM_PART &&
          ENG_WIND_BOW.mem <= ENG_MEM_PART &&
          ENG_TEXTURA.mem  <= ENG_MEM_PART);
    check("N_ENGNAME[71..73] match ENGINES->name",
          str_eq(N_ENGNAME[ENGI_TZFM_LPG], "TZFM-LPG") && str_eq(ENG_TZFM_LPG.name, "TZFM-LPG") &&
          str_eq(N_ENGNAME[ENGI_WIND_BOW], "WIND-BOW") && str_eq(ENG_WIND_BOW.name, "WIND-BOW") &&
          str_eq(N_ENGNAME[ENGI_TEXTURA],  "TEXTURA")  && str_eq(ENG_TEXTURA.name,  "TEXTURA"));
    check("Wave 5 IDs not retired and resolve to self",
          !ul_engine_is_retired(ENGI_TZFM_LPG) && ul_engine_resolve_alias(ENGI_TZFM_LPG) == ENGI_TZFM_LPG &&
          !ul_engine_is_retired(ENGI_WIND_BOW) && ul_engine_resolve_alias(ENGI_WIND_BOW) == ENGI_WIND_BOW &&
          !ul_engine_is_retired(ENGI_TEXTURA)  && ul_engine_resolve_alias(ENGI_TEXTURA)  == ENGI_TEXTURA);
    check("Wave 5 family placement (FM/CHS, PHYS, BIO/PR)",
          ul_efam_of_eng(ENGI_TZFM_LPG) == UL_EFAM_FM &&
          ul_efam_of_eng(ENGI_WIND_BOW) == UL_EFAM_PHY &&
          ul_efam_of_eng(ENGI_TEXTURA)  == UL_EFAM_BIO);
    check("PRESET_CAT lengths match npresets (24, 28, 32)",
          strlen(PRESET_CAT[ENGI_TZFM_LPG]) == ENG_TZFM_LPG.npresets && ENG_TZFM_LPG.npresets == 24u &&
          strlen(PRESET_CAT[ENGI_WIND_BOW]) == ENG_WIND_BOW.npresets && ENG_WIND_BOW.npresets == 28u &&
          strlen(PRESET_CAT[ENGI_TEXTURA])  == ENG_TEXTURA.npresets  && ENG_TEXTURA.npresets  == 32u);
    check("UL_HELP_ENG[71..73] populated",
          UL_HELP_ENG[ENGI_TZFM_LPG].method[0] && UL_HELP_ENG[ENGI_TZFM_LPG].character[0] &&
          UL_HELP_ENG[ENGI_WIND_BOW].method[0] && UL_HELP_ENG[ENGI_WIND_BOW].character[0] &&
          UL_HELP_ENG[ENGI_TEXTURA].method[0]  && UL_HELP_ENG[ENGI_TEXTURA].character[0]);
    check("ENG_RENDER_F32[71..73] registered to native float32 renderers",
          ENG_RENDER_F32[ENGI_TZFM_LPG] == tzfm_lpg_render_f32 &&
          ENG_RENDER_F32[ENGI_WIND_BOW] == wind_bow_render_f32 &&
          ENG_RENDER_F32[ENGI_TEXTURA]  == textura_render_f32);
    check("UL_FLT_SLOT_ENC & MIDI_CC_ENG match for 71..73",
          UL_FLT_SLOT_ENC[ENGI_TZFM_LPG] == 0x80u && MIDI_CC_ENG[ENGI_TZFM_LPG] == 0x80u &&
          UL_FLT_SLOT_ENC[ENGI_WIND_BOW] == 0x67u && MIDI_CC_ENG[ENGI_WIND_BOW] == 0x67u &&
          UL_FLT_SLOT_ENC[ENGI_TEXTURA]  == 0x56u && MIDI_CC_ENG[ENGI_TEXTURA]  == 0x56u);
    check("eng_caps() safe for parallel voices on Wave 5",
          eng_caps(&ENG_TZFM_LPG) == 0u &&
          eng_caps(&ENG_WIND_BOW) == 0u &&
          eng_caps(&ENG_TEXTURA)  == 0u);

    /* 2. Control Plane: set_engine() + ED_CRV op 112 sub 1 / 2 / 7 */
    {
        uint32_t seen_tz = 0u, seen_wb = 0u, seen_tx = 0u;
        set_engine(0u);
        for (i = 0u; i < NENG_SHOWN; i++) {
            uint8_t step_msg[3] = {112u, 1u, 1u};
            ed_crv_handle(ED_CRV, step_msg, 3u);
            if (TSEL->eng_req == ENGI_TZFM_LPG) seen_tz++;
            if (TSEL->eng_req == ENGI_WIND_BOW) seen_wb++;
            if (TSEL->eng_req == ENGI_TEXTURA)  seen_tx++;
        }
        check("op 112 sub 1 cycles through all 58 engines incl. #71, #72, #73",
              seen_tz == 1u && seen_wb == 1u && seen_tx == 1u);

        const uint32_t W5[3] = { ENGI_TZFM_LPG, ENGI_WIND_BOW, ENGI_TEXTURA };
        for (i = 0u; i < 3u; i++) {
            uint8_t msg2[3] = {112u, 2u, (uint8_t)W5[i]};
            uint8_t msg7[3] = {112u, 7u, 1u};
            ed_crv_handle(ED_CRV, msg2, 3u);
            check("op 112 sub 2 selects Wave 5 engine", TSEL->eng_req == W5[i] && TSEL->preset == 0u);
            ed_crv_handle(ED_CRV, msg7, 3u);
            check("op 112 sub 7 steps preset 0 -> 1", TSEL->eng_req == W5[i] && TSEL->preset == 1u);
        }
    }

    /* 3. Direct Float32 Bus Execution: voice.c -> fx.c -> audio_block_f32() */
    {
        const uint32_t W5[3] = { ENGI_TZFM_LPG, ENGI_WIND_BOW, ENGI_TEXTURA };
        for (i = 0u; i < 3u; i++) {
            uint32_t ei = W5[i];
            float out_l[CTL], out_r[CTL];
            double sq_l = 0.0, sq_r = 0.0;
            float max_pk = 0.0f;
            int nans = 0, clips = 0;
            uint32_t blk, k;

            reset_workstation();
            set_engine_of(&trk[0], ei);
            apply_preset_to(&trk[0], 0u);
            trk[0].engine = trk[0].eng_req;
            trk[0].p[P_LEVEL] = 104;
            trk[0].p[P_VOICE] = V_POLY;
            /* Disable FX sends to verify raw float32 voice path cleanliness too */
            trk[0].p[P_CHOR] = 0;
            trk[0].p[P_DLY] = 0;
            trk[0].p[P_REV] = 0;

            /* Warmup block to settle engine memory */
            audio_block_f32(out_l, out_r, CTL);
            trk_note_on(&trk[0], 60u, 112u);
            trk_note_on(&trk[0], 64u, 108u);
            trk_note_on(&trk[0], 67u, 104u);

            int f32_active = 1;
            for (blk = 0u; blk < 128u; blk++) {
                audio_block_f32(out_l, out_r, CTL);
                if (!audio_blk_f32_valid || !ul_f32_out_valid || !ul_v_f32_on[0])
                    f32_active = 0;
                for (k = 0u; k < CTL; k++) {
                    float l = out_l[k], r = out_r[k];
                    if (!isfinite(l) || !isfinite(r)) { nans++; continue; }
                    if (fabsf(l) >= 0.98f || fabsf(r) >= 0.98f) clips++;
                    if (fabsf(l) > max_pk) max_pk = fabsf(l);
                    if (fabsf(r) > max_pk) max_pk = fabsf(r);
                    sq_l += (double)l * (double)l;
                    sq_r += (double)r * (double)r;
                }
            }
            double rms = sqrt(0.5 * (sq_l + sq_r) / (double)(128u * CTL));
            printf("  %s f32 audio_block_f32: rms=%.4f pk=%.4f nan=%d clip=%d\n",
                   ENGINES[ei]->name, rms, max_pk, nans, clips);
            check("audio_block_f32 active, finite, zero-clip, audible RMS",
                  f32_active && nans == 0 && clips == 0 && rms > 0.05 && max_pk < 0.90f);
        }
    }

    /* 4. .f12 Project Save/Load Round-Trip with #71, #72, #73 */
    {
        reset_workstation();
        trk_init_sound(&trk[0], ENGI_TZFM_LPG, 3u);
        trk[0].p[P_E2] = 44; trk[0].p[P_E4] = 91; trk[0].p[P_E7] = 102;
        trk_init_sound(&trk[1], ENGI_WIND_BOW, 20u);
        trk[1].p[P_E1] = 95; trk[1].p[P_E5] = 88; trk[1].p[P_E6] = 104;
        trk_init_sound(&trk[2], ENGI_TEXTURA, 12u);
        trk[2].p[P_E1] = 77; trk[2].p[P_E2] = 63; trk[2].p[P_E5] = 81;
        trk_init_sound(&trk[3], ENGI_SPECTRA, 2u);

        uint32_t f12_len = proj_save_f12(f12_buf, sizeof f12_buf);
        check(".f12 save succeeds with Wave 5 tracks", f12_len > F12_HDR_SZ);

        reset_workstation();
        check(".f12 load succeeds", proj_load_f12(f12_buf, f12_len) == 1);
        check(".f12 restores T0=#71 TZFM-LPG preset 3 & params",
              trk[0].eng_req == ENGI_TZFM_LPG && trk[0].preset == 3u &&
              trk[0].p[P_E2] == 44 && trk[0].p[P_E4] == 91 && trk[0].p[P_E7] == 102);
        check(".f12 restores T1=#72 WIND-BOW preset 20 & params",
              trk[1].eng_req == ENGI_WIND_BOW && trk[1].preset == 20u &&
              trk[1].p[P_E1] == 95 && trk[1].p[P_E5] == 88 && trk[1].p[P_E6] == 104);
        check(".f12 restores T2=#73 TEXTURA preset 12 & params",
              trk[2].eng_req == ENGI_TEXTURA && trk[2].preset == 12u &&
              trk[2].p[P_E1] == 77 && trk[2].p[P_E2] == 63 && trk[2].p[P_E5] == 81);
        check(".f12 restores T3=#70 SPECTRA preset 2",
              trk[3].eng_req == ENGI_SPECTRA && trk[3].preset == 2u);
    }

    printf("Result: %d passed, %d failed\n", g_pass, g_fail);
    return g_fail ? 1 : 0;
}
