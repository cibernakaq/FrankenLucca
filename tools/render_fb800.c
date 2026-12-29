/* SPDX-License-Identifier: GPL-3.0-only */
/* Native 800x600 HD Widescreen manual screenshot renderer for FrankenLucca Unleashed. */
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "../daw/src/fl_daw_core.c"

static void step_ms(fl_daw_t *ctx, uint32_t ms)
{
    static uint32_t ui_tick = 0u;
    uint32_t i;
    for (i = 0u; i < ms; i++) {
        daw_step_ms(ctx);
        ui_input();
        if (++ui_tick >= 16u) {
            ui_tick = 0u;
            ui_draw();
        }
    }
}

static void press_btn(fl_daw_t *ctx, uint32_t role, uint32_t hold_ms)
{
    uint32_t bit = 1u << panel.btn[role % NB];
    fm1_in.buttons |= bit;
    daw_btn_edges |= bit;
    step_ms(ctx, hold_ms);
    fm1_in.buttons &= ~bit;
    daw_btn_released |= bit;
    step_ms(ctx, 120u);
}

static void turn_enc(fl_daw_t *ctx, uint32_t role, int32_t steps)
{
    int32_t s = steps < 0 ? -1 : 1;
    int32_t c = steps < 0 ? -steps : steps;
    int32_t i;
    for (i = 0; i < c; i++) {
        daw_enc_accum[panel.enc[role % NE] % 7u] += s * panel.dir[role % NE];
        step_ms(ctx, 45u);
    }
}

static void write_ppm(const char *dir, const char *slug)
{
    char path[512];
    FILE *f;
    uint32_t i, n = 800u * 600u;
    uint8_t *rgb;
    /* Clear any transient first-tap or notice toast so manual captures stay clean. */
    ui.msg_t = 0u;
    ui.msg[0] = '\0';
    ui.msg2[0] = '\0';
    lcd_fill(0u, 0u, 800u, 600u, T_BG);
    ui.force = 1u;
    ui_draw();
    snprintf(path, sizeof path, "%s/%s.ppm", dir, slug);
    f = fopen(path, "wb");
    if (!f) { fprintf(stderr, "Cannot open %s\n", path); exit(1); }
    fprintf(f, "P6\n800 600\n255\n");
    rgb = (uint8_t *)malloc(n * 3u);
    if (!rgb) exit(2);
    for (i = 0u; i < n; i++) {
        uint16_t raw = daw_fb[i];
        uint16_t px = (uint16_t)((raw >> 8) | (raw << 8));
        uint8_t r5 = (uint8_t)((px >> 11) & 31u);
        uint8_t g6 = (uint8_t)((px >> 5) & 63u);
        uint8_t b5 = (uint8_t)(px & 31u);
        rgb[i * 3u + 0u] = (uint8_t)((r5 << 3) | (r5 >> 2));
        rgb[i * 3u + 1u] = (uint8_t)((g6 << 2) | (g6 >> 4));
        rgb[i * 3u + 2u] = (uint8_t)((b5 << 3) | (b5 >> 2));
    }
    fwrite(rgb, 1u, n * 3u, f);
    free(rgb);
    fclose(f);
    printf("[PPM 800] %-18s ui='%s'\n", slug,
           ui.menu ? "MENU" : (name_on() ? "NAME" : (ui.home ? "HOME" : cur_page()->title)));
}

static void go_page_title(fl_daw_t *ctx, const char *title)
{
    int i;
    for (i = 0; i < 64; i++) {
        if (!ui.home && strcmp(cur_page()->title, title) == 0)
            return;
        turn_enc(ctx, EN_SELECT, 1);
    }
    fprintf(stderr, "WARNING: page '%s' not reached (at '%s')\n", title,
            ui.home ? "HOME" : cur_page()->title);
}

static void go_exact_title(fl_daw_t *ctx, const char *title)
{
    uint32_t p;
    (void)ctx;
    for (p = 0u; p < NPAGES; p++) {
        if (strcmp(PAGES[p].title, title) == 0) {
            ui.home = 0u;
            ui.page = (uint8_t)p;
            ui.force = 1u;
            step_ms(ctx, 60u);
            return;
        }
    }
    go_page_title(ctx, title);
}

static void send_midi3(uint8_t st, uint8_t d1, uint8_t d2)
{
    midi_enqueue(((uint32_t)(st >> 4) & 0x0Fu) | ((uint32_t)st << 8) | ((uint32_t)(d1 & 127u) << 16) | ((uint32_t)(d2 & 127u) << 24), 1u);
}

static void pick_engine(fl_daw_t *ctx, uint32_t eng_id)
{
    set_engine_of(&trk[song.sel % NTRK], eng_id);
    step_ms(ctx, 120u);
    send_midi3(0x90u, 60u, 110u);
    send_midi3(0x90u, 64u, 100u);
    send_midi3(0x90u, 67u, 100u);
    step_ms(ctx, 120u);
}

static void capture_named_slug(fl_daw_t *ctx, const char *out_dir, const char *slug, const char *page_opt)
{
    if (strcmp(slug, "home") == 0 || strcmp(slug, "fw_home") == 0) {
        ui.home = 1u; ui.menu = 0u; step_ms(ctx, 60u);
        write_ppm(out_dir, slug);
    } else if (strcmp(slug, "fw_mixer") == 0) {
        press_btn(ctx, B_HOME, 45u);
        write_ppm(out_dir, slug);
    } else if (strcmp(slug, "fw_parts") == 0) {
        press_btn(ctx, B_HOME, 45u); go_page_title(ctx, "PARTS");
        write_ppm(out_dir, slug);
    } else if (strcmp(slug, "fw_edit_filter") == 0) {
        press_btn(ctx, B_EDIT, 45u); go_page_title(ctx, "FILTER");
        write_ppm(out_dir, slug);
    } else if (strcmp(slug, "fw_env") == 0) {
        press_btn(ctx, B_ENV, 45u); write_ppm(out_dir, slug);
    } else if (strcmp(slug, "fw_lfo") == 0) {
        press_btn(ctx, B_LFO, 45u); write_ppm(out_dir, slug);
    } else if (strcmp(slug, "fw_fx") == 0) {
        press_btn(ctx, B_FX, 45u); go_page_title(ctx, "FX"); write_ppm(out_dir, slug);
    } else if (strcmp(slug, "fw_seq_step") == 0) {
        press_btn(ctx, B_SEQ, 45u); go_page_title(ctx, "STEP"); write_ppm(out_dir, slug);
    } else if (strcmp(slug, "fw_save_presets") == 0) {
        press_btn(ctx, B_SAVE, 45u); go_page_title(ctx, "PRESETS"); write_ppm(out_dir, slug);
    } else if (strcmp(slug, "fw_midi_lib") == 0) {
        go_exact_title(ctx, "MIDI LIB"); write_ppm(out_dir, slug);
    } else if (strcmp(slug, "fw_midi_mix") == 0) {
        go_exact_title(ctx, "MIDI MIX"); write_ppm(out_dir, slug);
    } else if (strcmp(slug, "fw_midi_seq") == 0) {
        go_exact_title(ctx, "MIDI>SEQ"); write_ppm(out_dir, slug);
    } else if (strcmp(slug, "fw_phrases") == 0) {
        go_exact_title(ctx, "PHRASES"); write_ppm(out_dir, slug);
    } else if (strcmp(slug, "fw_gen_lab_pro") == 0) {
        (void)ul_gen_apply_unified(&trk[0], 0u, SGEN_SIEVES, UGRUN_PRINT);
        ul_gen_trk[0].engine = SGEN_SIEVES;
        ul_gen_trk[0].run_mode = UGRUN_PRINT;
        ul_gen_trk[0].active = 1u;
        go_exact_title(ctx, "GEN");
        write_ppm(out_dir, slug);
    } else if (strcmp(slug, "fw_tessera_generate") == 0) {
        ts_cfg.lf.gen_style = 0u; /* AUTUMN */
        ts_cfg.meter_mode = 2u;   /* AKSAK */
        ts_cfg.dur_mode = 1u;     /* LOOP 16 */
        ts_cfg.speac_en = 1u;
        ts_generate_piece();
        go_exact_title(ctx, "GENERATE");
        write_ppm(out_dir, slug);
    } else if (strcmp(slug, "fw_tessera_cords32") == 0) {
        ts_ensure_defaults();
        ts_cfg.cords[0].on = 1u; ts_cfg.cords[0].src = TS_CS_TIDE1; ts_cfg.cords[0].dst = TS_CD_CUT; ts_cfg.cords[0].amt = 48;
        ts_cfg.cords[1].on = 1u; ts_cfg.cords[1].src = TS_CS_SWARM1; ts_cfg.cords[1].dst = TS_CD_REV; ts_cfg.cords[1].amt = -28;
        ts_cfg.cords[16].on = 1u; ts_cfg.cords[16].src = TS_CS_TIDE2; ts_cfg.cords[16].dst = TS_CD_CUT; ts_cfg.cords[16].amt = 36;
        ts_cfg.cords[20].on = 1u; ts_cfg.cords[20].src = TS_CS_SWARM4; ts_cfg.cords[20].dst = TS_CD_LEVEL; ts_cfg.cords[20].amt = 24;
        ts_cfg.cords[24].on = 1u; ts_cfg.cords[24].src = TS_CS_TIDE3; ts_cfg.cords[24].dst = TS_CD_ENV_FLT; ts_cfg.cords[24].amt = -32;
        ts_cfg.cords[29].on = 1u; ts_cfg.cords[29].src = TS_CS_SWARM2; ts_cfg.cords[29].dst = TS_CD_CUT; ts_cfg.cords[29].amt = 40;
        ts_ui_cord_sel = 16u; /* show bank 17..32 */
        go_exact_title(ctx, "CORDS");
        write_ppm(out_dir, slug);
    } else if (strcmp(slug, "fw_tessera_tide_swm") == 0) {
        ts_ensure_defaults();
        ts_ui_sublayer = 0u;
        go_exact_title(ctx, "TIDE SWM");
        write_ppm(out_dir, slug);
    } else if (strcmp(slug, "fw_gen_edit_code") == 0) {
        const char *expr = "3@0 & (4@1 | !5@2)";
        (void)ul_gedit_compile_code(0u, SGEN_SIEVES, expr, (uint32_t)strlen(expr));
        ul_gen_trk[0].engine = SGEN_SIEVES;
        ul_gen_trk[0].edit_tab = 0u;
        go_exact_title(ctx, "GEN EDIT");
        write_ppm(out_dir, slug);
    } else if (strcmp(slug, "fw_gen_edit_grid") == 0) {
        uint32_t r, c;
        for (r = 0u; r < 16u; r++)
            for (c = 0u; c < 16u; c++)
                ul_gen_life16[0][r][c] = (uint8_t)(((r + c) % 3u == 0u || (r == 7u && c >= 5u && c <= 10u)) ? 1u : 0u);
        ul_gen_quad[0][0][0] = 12u; ul_gen_quad[0][1][2] = 9u; ul_gen_quad[0][2][1] = 14u; ul_gen_quad[0][3][3] = 7u;
        ul_gen_trk[0].engine = SGEN_LIFE2D;
        ul_gen_trk[0].edit_tab = 1u;
        go_exact_title(ctx, "GEN EDIT");
        write_ppm(out_dir, slug);
    } else if (strcmp(slug, "fw_flav_lock") == 0) {
        ul_flavour_set_amt(0u, 65u);
        ul_notelock_set(0u, 0u, 1, 24, -12, -20, 18);
        ul_notelock_set(0u, 4u, 1, -18, 16, 12, -8);
        ul_notelock_set(0u, 7u, 1, 32, 8, 28, 24);
        go_exact_title(ctx, "FLAV LOCK");
        write_ppm(out_dir, slug);
    } else if (strcmp(slug, "fw_fm6_dx7_bank") == 0) {
        pick_engine(ctx, ENGI_FM6);
        go_exact_title(ctx, "DX7 BANK");
        write_ppm(out_dir, slug);
    } else if (strcmp(slug, "fw_arp_pro") == 0) {
        trk[0].p[P_AMODE] = AM_NEUCLID;
        trk[0].p[P_ARATE] = 2;
        trk[0].p[P_AGATE] = 75;
        go_exact_title(ctx, "ARP PRO");
        write_ppm(out_dir, slug);
    } else if (strcmp(slug, "menu_800") == 0) {
        ui.home = 0u; ui.menu = 1u; ui.menu_sel = 0u; step_ms(ctx, 30u);
        write_ppm(out_dir, slug); ui.menu = 0u;
    } else if (strcmp(slug, "name_800") == 0) {
        name_open(NK_USER_SAVE, 0u); step_ms(ctx, 30u);
        write_ppm(out_dir, slug); name_close();
    } else if (page_opt && page_opt[0]) {
        go_exact_title(ctx, page_opt);
        write_ppm(out_dir, slug);
    } else {
        fprintf(stderr, "Unknown manifest slug '%s'\n", slug);
    }
}

int main(int argc, char **argv)
{
    const char *out_dir = "build/screens_800";
    const char *manifest_path = 0;
    int home_only = 0;
    int ai;
    for (ai = 1; ai < argc; ai++) {
        if (strcmp(argv[ai], "--home") == 0)
            home_only = 1;
        else if (strcmp(argv[ai], "--manifest") == 0 && ai + 1 < argc)
            manifest_path = argv[++ai];
        else if (strcmp(argv[ai], "--out-dir") == 0 && ai + 1 < argc)
            out_dir = argv[++ai];
        else
            out_dir = argv[ai];
    }
    fl_daw_t *ctx = fl_daw_create(44100.0);
    if (!ctx) return 1;
    step_ms(ctx, 2000u);
    /* Suppress first-time "HOLD [...] QUICK" onboarding toasts during automated captures. */
    layer_seen = 0xFFu;

    send_midi3(0x90u, 60u, 108u);
    send_midi3(0x90u, 64u, 100u);
    send_midi3(0x90u, 67u, 104u);
    step_ms(ctx, 120u);

    if (manifest_path) {
        FILE *mf = fopen(manifest_path, "r");
        char line[256];
        if (!mf) { fprintf(stderr, "Cannot open manifest %s\n", manifest_path); fl_daw_destroy(ctx); return 2; }
        while (fgets(line, (int)sizeof line, mf)) {
            char *p = line;
            while (*p == ' ' || *p == '\t') p++;
            if (*p == '\0' || *p == '\n' || *p == '\r' || *p == '#') continue;
            {
                char *end = p + strlen(p);
                while (end > p && (end[-1] == '\n' || end[-1] == '\r' || end[-1] == ' ' || end[-1] == '\t')) *--end = '\0';
            }
            char *sep = strchr(p, ' ');
            if (!sep) sep = strchr(p, '\t');
            if (sep) {
                *sep++ = '\0';
                while (*sep == ' ' || *sep == '\t') sep++;
            }
            capture_named_slug(ctx, out_dir, p, sep);
        }
        fclose(mf);
        send_midi3(0xB0u, 123u, 0u);
        step_ms(ctx, 40u);
        fl_daw_destroy(ctx);
        return 0;
    }

    /* 1. Home */
    write_ppm(out_dir, "home");
    if (home_only) {
        send_midi3(0xB0u, 123u, 0u);
        step_ms(ctx, 40u);
        fl_daw_destroy(ctx);
        return 0;
    }

    /* 2. 4-Track Mixer & PARTS */
    press_btn(ctx, B_HOME, 45u);
    write_ppm(out_dir, "fw_mixer");
    go_page_title(ctx, "PARTS");
    write_ppm(out_dir, "fw_parts");

    /* 3. EDIT FILTER + VITALIS */
    press_btn(ctx, B_EDIT, 45u);
    go_page_title(ctx, "FILTER");
    write_ppm(out_dir, "fw_edit_filter");

    pick_engine(ctx, ENGI_VITALIS);
    press_btn(ctx, B_EDIT, 45u);
    go_page_title(ctx, "VITALIS");
    write_ppm(out_dir, "fw_vitalis");

    ul_vitalis_dual[0].warp_b_mode = 3u;
    ul_vitalis_dual[0].warp_b_amt = 65u;
    ul_vitalis_dual[0].smooth_cubic = 1u;
    ul_vitalis_dual[0].chain_order = 0u;
    step_ms(ctx, 60u);
    write_ppm(out_dir, "vitalis_dual_800");

    ul_osc_view_mode[0] = UL_OSC_VIEW_3DWT;
    step_ms(ctx, 40u);
    write_ppm(out_dir, "vitalis_3d_800");
    ul_osc_view_mode[0] = UL_OSC_VIEW_WAVE;

    /* 4. ENV, LFO, FX > FX & HOLD = FX */
    press_btn(ctx, B_ENV, 45u);
    write_ppm(out_dir, "fw_env");

    press_btn(ctx, B_LFO, 45u);
    write_ppm(out_dir, "fw_lfo");

    press_btn(ctx, B_FX, 45u);
    go_page_title(ctx, "FX");
    trk[0].p[P_DIST] = 48;
    trk[0].p[P_CHOR] = 68;
    trk[0].p[P_DLY]  = 84;
    trk[0].p[P_REV]  = 96;
    step_ms(ctx, 60u);
    write_ppm(out_dir, "fw_fx");

    /* 5. SEQ > STEP & SAVE > PRESETS */
    press_btn(ctx, B_SEQ, 45u);
    go_page_title(ctx, "STEP");
    write_ppm(out_dir, "fw_seq_step");

    press_btn(ctx, B_SAVE, 45u);
    go_page_title(ctx, "PRESETS");
    write_ppm(out_dir, "fw_save_presets");

    /* 6. Extended 800x600 showcase captures (Engines, FX, Tessera, Afro-Peruvian, User DSP) */
    {
        static const struct { uint32_t eng; const char *page; const char *slug; } eng_shots[] = {
            { ENGI_FAUNA,     "EDIT 1",   "fw_fauna" },
            { ENGI_ATTRACTOR, "EDIT 1",   "fw_attractor" },
            { ENGI_SPECTRA,   "EDIT 1",   "fw_spectra" },
            { ENGI_MOSAIC,    "EDIT 1",   "fw_mosaic" },
            { ENGI_VAPRO,     "EDIT 1",   "fw_vapro" },
            { ENGI_VAPRO,     "VA PRO+",  "vapro_pro_480" },
            { ENGI_FRODHES,   "EDIT 1",   "fw_frodhes" },
            { ENGI_GRIMM,     "EDIT 1",   "fw_grimm" },
            { ENGI_BSMONO,    "EDIT 1",   "fw_bsmono" },
            { ENGI_NOISEPRO,  "EDIT 1",   "fw_noisepro" },
            { ENGI_NEURAL,    "EDIT 1",   "fw_neural" },
            { ENGI_PULSAR,    "EDIT 1",   "fw_pulsar" },
            { ENGI_SCANNED,   "EDIT 1",   "fw_scanned" },
            { ENGI_USERDSP,   "EDIT 1",   "userdsp_480" },
            { ENGI_PLATE_2D,  "EDIT 1",   "fw_plate2d" },
            { ENGI_TAPETRON,  "EDIT 1",   "fw_tapetron" },
            { ENGI_COLLIDE_NL,"EDIT 1",   "fw_collide_nl" },
            { ENGI_SWARM_3D,  "EDIT 1",   "fw_swarm3d" },
        };
        uint32_t k;
        for (k = 0u; k < sizeof(eng_shots) / sizeof(eng_shots[0]); k++) {
            pick_engine(ctx, eng_shots[k].eng);
            go_exact_title(ctx, eng_shots[k].page);
            write_ppm(out_dir, eng_shots[k].slug);
        }
    }

    /* Afro-Peruvian DRUM Kit on #10 DRUM Grid */
    pick_engine(ctx, ENGI_DRUM);
    apply_preset_to(&trk[song.sel % NTRK], 18u); /* Festejo Peruano Kit */
    step_ms(ctx, 80u);
    go_exact_title(ctx, "STEP");
    write_ppm(out_dir, "fw_drum_afropr");

    /* FX suite + HOLD FX */
    go_exact_title(ctx, "MI FX");
    write_ppm(out_dir, "fx_mifx_480");
    go_exact_title(ctx, "DLY 3");
    write_ppm(out_dir, "fx_dly3_480");
    go_exact_title(ctx, "VOCODER");
    write_ppm(out_dir, "fx_vocod_480");
    go_exact_title(ctx, "MASTER");
    write_ppm(out_dir, "fx_master_480");
    {
        uint32_t fx_bit = 1u << panel.btn[B_FX % NB];
        fm1_in.buttons |= fx_bit;
        daw_btn_edges |= fx_bit;
        step_ms(ctx, 420u);
        write_ppm(out_dir, "fw_hold_fx");
        fm1_in.buttons &= ~fx_bit;
        daw_btn_released |= fx_bit;
        step_ms(ctx, 120u);
    }

    /* ARP 3 + Tessera + GEN LAB + Save Waypoints */
    go_exact_title(ctx, "ARP 3");
    write_ppm(out_dir, "arp3_480");
    go_exact_title(ctx, "LIVE GEN");
    write_ppm(out_dir, "ts_cords_480");
    go_exact_title(ctx, "LANDSCPE");
    write_ppm(out_dir, "ts_land_480");
    go_exact_title(ctx, "GEN");
    write_ppm(out_dir, "ts_matrix_480");
    go_exact_title(ctx, "WAYPNTS");
    write_ppm(out_dir, "fw_save_waypoints");

    /* 7. MENU & NAME 800x600 modals */
    ui.home = 0u;
    ui.menu = 1u;
    ui.menu_sel = 0u;
    step_ms(ctx, 30u);
    write_ppm(out_dir, "menu_800");
    ui.menu = 0u;

    name_open(NK_USER_SAVE, 0u);
    step_ms(ctx, 30u);
    write_ppm(out_dir, "name_800");
    name_close();

    send_midi3(0xB0u, 123u, 0u);
    step_ms(ctx, 40u);
    fl_daw_destroy(ctx);
    return 0;
}
