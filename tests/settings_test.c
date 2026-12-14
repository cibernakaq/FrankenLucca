/* SPDX-License-Identifier: GPL-3.0-only */
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <assert.h>
#define __attribute__(x)
#if FELUCCA_UNLEASHED
#define NENGINES 85u
#define ENGI_DIGITAL 1u
#define PRESET_INIT_SLOT 0xFFFEu
#else
#define NENGINES 9u
#endif
#define UP_SLOTS 32u
#define ENGI_SAMPLE 4u                           /* (core.h: SAMPLE, DRUM, the retired PERC set) */
#define ENGI_DRUM 10u
#define SMP_SET_PERC 4u
static uint8_t fx_lowcut;
#if FELUCCA_UNLEASHED
static int16_t panel_mknob[7];
static volatile uint8_t ul_curve_pro = 1u;
static volatile uint8_t fx_all_off;
static volatile uint8_t ul_mknobs_off;
static volatile uint8_t ul_takeover_join;
static volatile uint8_t ul_voice_alloc_active;
static volatile uint8_t mw_default_mode;
static volatile uint8_t ul_preset_fx_mode;
static uint8_t ul_list_cat;
static uint8_t *qr_persist_tab;
#endif
static void fm1_led_key(unsigned k, int on) { (void)k; (void)on; }
static int fm1_enc_take(unsigned k) { (void)k; return 0; }
static void lcd_sync(void) {}
static void lcd_power(uint32_t s) { (void)s; }   /* (MENU > SCREEN OFF: lcd.c) */
static void lcd_wake_now(void) {}
static void lcd_blit(uint32_t x, uint32_t y, uint32_t w, uint32_t h, const uint16_t *p)
{ (void)x; (void)y; (void)w; (void)h; (void)p; }
#include "../firmware/src/gfx.c"
#include "../firmware/src/panel.c"
static void settings_save(void) {}
#if __has_include("../firmware/src/favorites.c")
#include "../firmware/src/favorites.c"
#endif
#include "../firmware/src/settings_persist.c"
int main(void)
{
    persist_t original = {0}, p;
    original.magic = PERSIST_MAGIC;
    original.palette = 4; original.bold = original.lowcut = original.zoom = 1;   /* old id 4: MONO, now GREY */
    original.panel = PANEL_DEFAULT; original.panel.enc[0] = 3;
    original.favorites.factory[8][0] = 1;
    original.favorites.user = 1u << 31; original.favorites.filter = 1;
#if FELUCCA_UNLEASHED
    original.favorites.factory[ENGI_DIGITAL][29] = 1u; /* VIVID LCD tone (normalized from 0 -> 1 on import) */
#endif
    p = original;
    assert(settings_import(&p, sizeof p) == 1); settings_init();
    assert(settings.palette == UI_GREY_INDEX && fx_lowcut && settings.zoom && panel.enc[0] == 3);
    assert(p.palette == palette_to_stored(UI_GREY_INDEX));        /* migrated in place */
    {   /* every old id maps to a palette; tagged ids round trip; anything else is GREY */
        persist_t q = original;
        for (uint32_t i = 0; i < 20u; i++) assert(palette_from_stored(i) < NPALETTES);
        assert(palette_from_stored(13) == 6u && palette_from_stored(11) == 7u && palette_from_stored(19) == 7u);
        for (uint32_t i = 0; i < NPALETTES; i++) assert(palette_from_stored(palette_to_stored(i)) == i);
        assert(palette_from_stored(40) == UI_GREY_INDEX && !palette_stored_ok(40) && palette_stored_ok(3));
        /* 1.0.2: the old MONO keeps its id as GREY (a saved MONO looks the same); the new black and white MONO is
         * appended, a new id */
        assert(palette_from_stored(UI_PAL_TAG + 0u) == UI_GREY_INDEX && !strcmp(UI_PALETTES[UI_GREY_INDEX].name, "GREY"));
#if !FELUCCA_UNLEASHED && (UI_NPALETTES < 21u)
        assert(UI_BW_INDEX == NPALETTES - 1u && !strcmp(UI_PALETTES[UI_BW_INDEX].name, "MONO") &&
               palette_from_stored(UI_PAL_TAG + UI_BW_INDEX) == UI_BW_INDEX && palette_stored_ok(UI_PAL_TAG + UI_BW_INDEX));
#else
        assert(NPALETTES >= 21u && UI_BW_INDEX == 9u && UI_BW_INDEX < NPALETTES &&
               !strcmp(UI_PALETTES[UI_BW_INDEX].name, "MONO") &&
               palette_from_stored(UI_PAL_TAG + UI_BW_INDEX) == UI_BW_INDEX && palette_stored_ok(UI_PAL_TAG + UI_BW_INDEX));
#endif
        /* Unleashed palettes 10..20 (when present in UI_PALETTES): tagged round-trip + settings export/import */
        if (NPALETTES >= 21u) {
            for (uint32_t i = 10u; i < NPALETTES; i++) {
                uint32_t stored = palette_to_stored(i);
                assert(stored == UI_PAL_TAG + i && palette_stored_ok(stored) && palette_from_stored(stored) == i);
                settings.palette = i;
                settings_export(&q);
                assert(q.palette == stored);
                settings.palette = UI_GREY_INDEX;
                assert(settings_import(&q, sizeof q) == 1);
                settings_init();
                assert(settings.palette == i && ux.pal[0] == UI_PALETTES[i].c1);
            }
            assert(!palette_stored_ok(UI_PAL_TAG + NPALETTES) &&
                   palette_from_stored(UI_PAL_TAG + NPALETTES) == UI_GREY_INDEX);
        }
        q.palette = palette_to_stored(5);
        assert(settings_import(&q, sizeof q) == 1 && settings.palette == 5u);
        settings.magic = SETTINGS_MAGIC_OLD; settings.palette = 13; settings_init();   /* retained SET3 */
        assert(settings.magic == SETTINGS_MAGIC && settings.palette == 6u);
        p = original; assert(settings_import(&p, sizeof p) == 1); settings_init();
    }
#ifdef FELUCCA_FAVORITES
    assert(favorite_has(8, 0) && favorite_has(NENGINES, 31) && favorites.filter);
    {   /* SAMPLE's PERC starred (preset 4, retired): DRUM's kit (preset 0) instead; SAMPLE's others kept; twice the same */
        persist_t q = original;
        q.favorites.factory[ENGI_SAMPLE][0] = 1u << SMP_SET_PERC | 1u << 2;
        assert(settings_import(&q, sizeof q) == 1 && favorites.factory[ENGI_SAMPLE][0] == 1u << 2 &&
               favorites.factory[ENGI_DRUM][0] == 1u);
        settings_export(&q);
        assert(settings_import(&q, sizeof q) == 1 && favorites.factory[ENGI_SAMPLE][0] == 1u << 2 &&
               favorites.factory[ENGI_DRUM][0] == 1u);
        p = original; assert(settings_import(&p, sizeof p) == 1);
    }
#endif
    settings.lowcut = 0;
    settings_export(&p);
    assert(!p.lowcut && p.bold == 1 && p.favorites.user == (1u << 31));   /* bold: kept as saved */
    assert(p.favorites.factory[8][0] == 1 && p.favorites.filter == 1);
    assert(p.panel.enc[0] == 3); /* saving one feature preserves the other */
    p = original; p.magic = 0x50455233u;
    assert(settings_import(&p, sizeof p - sizeof p.favorites) == 2);
    assert(p.bold == 1 && !p.favorites.user && !p.favorites.filter);
    settings_export(&p); assert(p.bold == 1); /* favorites-only preserves PER3 font */
    p = original; p.magic = 0x50455232u;
    assert(settings_import(&p, sizeof p - sizeof p.favorites - sizeof p.bold) == 2);
    assert(!p.bold && !p.favorites.user && settings.zoom && panel.enc[0] == 3);
    p = original; p.magic = 0x50455231u;
    memcpy((uint8_t *)&p + 8, &PANEL_DEFAULT, sizeof(panel_t));
    assert(settings_import(&p, 8 + sizeof(panel_t)) == 2);
    assert(!p.bold && !p.zoom && !p.lowcut && !p.favorites.user && panel.magic == PANEL_MAGIC);
    {   /* HOLD: in the retired bold field; older records (bold 0 / 1) are 0.4 s, and stay as saved */
        p = original; p.bold = 0;
        assert(settings_import(&p, sizeof p) == 1 && settings_hold == HOLD_DEF && HOLD_MS[settings_hold] == 400u);
        p = original;
        assert(settings_import(&p, sizeof p) == 1 && settings_hold == HOLD_DEF);
        settings_hold = 3;
        settings_export(&p);
        assert(hold_stored_ok(p.bold) && p.bold != 1u);
        settings_hold = 0;
        assert(settings_import(&p, sizeof p) == 1 && settings_hold == 3u && HOLD_MS[settings_hold] == 600u);
        settings_hold = HOLD_DEF;
        settings_export(&p);
        assert(p.bold == 0u && settings_import(&p, sizeof p) == 1 && settings_hold == HOLD_DEF);
        assert(!hold_stored_ok(2u) && !hold_stored_ok(HOLD_TAG + 4u) && hold_stored_ok(HOLD_TAG | 2u));
        p = original; p.magic = 0x50455231u;
        memcpy((uint8_t *)&p + 8, &PANEL_DEFAULT, sizeof(panel_t));
        settings_hold = 2;
        assert(settings_import(&p, 8 + sizeof(panel_t)) == 2 && settings_hold == HOLD_DEF);
    }
    {   /* LEDS: in the retired zoom field; older records (zoom 0 / 1) are DIM, and stay as saved; idempotent */
        persist_t q;
        p = original;                                   /* zoom 1: an older record's large readout */
        assert(settings_import(&p, sizeof p) == 1 && settings_leds == LEDS_DIM);
        q = p; settings_export(&q); assert(q.zoom == 1u);                  /* DIM: kept as saved */
        settings_leds = LEDS_INV;
        settings_export(&p);
        assert(p.zoom == (LEDS_TAG | LEDS_INV) && leds_stored_ok(p.zoom));
        q = p; settings_export(&q); assert(!memcmp(&q, &p, sizeof q));   /* a second save: the same record */
        settings_leds = LEDS_DIM;
        assert(settings_import(&p, sizeof p) == 1 && settings_leds == LEDS_INV);
        q = p; assert(settings_import(&q, sizeof q) == 1 && !memcmp(&q, &p, sizeof q));   /* import twice: the same */
        settings_leds = LEDS_DIM;
        settings_export(&p);
        assert(p.zoom == 0u && settings_import(&p, sizeof p) == 1 && settings_leds == LEDS_DIM);
        assert(leds_stored_ok(0u) && leds_stored_ok(1u) && !leds_stored_ok(2u) && leds_stored_ok(LEDS_TAG | 2u) &&
               leds_stored_ok(LEDS_TAG | 3u) && !leds_stored_ok(LEDS_TAG + 4u) && leds_from_stored(LEDS_TAG + 4u) == LEDS_DIM &&
               leds_from_stored(7u) == LEDS_DIM && leds_from_stored(2u) == LEDS_DIM);
        /* the modes appended (append-only: DIM 0, INV 1 as before): OFF 2, DIM LO 3, each saved and read back,
         * twice the same */
        {
            uint32_t m;
            static const uint32_t ADDED[2] = {LEDS_OFF, LEDS_DIM_LO};
            assert(LEDS_DIM == 0 && LEDS_INV == 1 && LEDS_OFF == 2 && LEDS_DIM_LO == 3 && LEDS_COUNT == 4);
            for (m = 0; m < 2u; m++) {
                settings_leds = (uint8_t)ADDED[m];
                settings_export(&p);
                assert(p.zoom == (LEDS_TAG | ADDED[m]) && leds_stored_ok(p.zoom));
                q = p; settings_export(&q); assert(!memcmp(&q, &p, sizeof q));
                settings_leds = LEDS_DIM;
                assert(settings_import(&p, sizeof p) == 1 && settings_leds == ADDED[m]);
            }
            settings_leds = LEDS_DIM;
            settings_export(&p);
            assert(p.zoom == 0u);
        }
        p = original; p.magic = 0x50455231u;           /* PER1: no zoom field, DIM */
        memcpy((uint8_t *)&p + 8, &PANEL_DEFAULT, sizeof(panel_t));
        settings_leds = LEDS_INV;
        assert(settings_import(&p, 8 + sizeof(panel_t)) == 2 && settings_leds == LEDS_DIM);
    }
#ifdef FELUCCA_FAVORITES
    {   /* 1.1 CLICK / CLICK LEVEL / COUNT-IN (ui.c ui_rec_prefs, favorites.factory[15][28]): 0 in every older record
         * (the defaults: OFF / MID / OFF); each field 0..2 kept, 3 (no value) back to 0, bits 6-7 kept; twice the same */
        persist_t q;
        uint32_t b;
        p = original; p.magic = 0x50455233u;            /* PER3 (no favorites): 0 */
        assert(settings_import(&p, sizeof p - sizeof p.favorites) == 2 && favorites.factory[15][28] == 0u);
        for (b = 0; b < 256u; b++) {
            uint32_t f, want = b;
            for (f = 0; f < 3u; f++)
                if (((b >> (2u * f)) & 3u) == 3u) want &= ~(3u << (2u * f));
            p = original; p.favorites.factory[15][28] = (uint8_t)b;
            assert(settings_import(&p, sizeof p) == 1 && favorites.factory[15][28] == want && p.favorites.factory[15][28] == want);
            q = p; assert(settings_import(&q, sizeof q) == 1 && !memcmp(&q, &p, sizeof q));
            settings_export(&q); assert(q.favorites.factory[15][28] == want);
        }
        p = original; assert(settings_import(&p, sizeof p) == 1);
    }
    {   /* 1.2 RESTORE LAST (ui.c PREF_RESTORE_OFF, bit 7 of MENU's flags, favorites.factory[15][30]): clear in every
         * older record = ON; set = OFF, kept as saved with the other flags */
        persist_t q;
        p = original; p.magic = 0x50455233u;
        assert(settings_import(&p, sizeof p - sizeof p.favorites) == 2 && !(favorites.factory[15][30] & 128u));
        p = original; p.favorites.factory[15][30] = 128u | 64u | 1u;
        assert(settings_import(&p, sizeof p) == 1 && favorites.factory[15][30] == (128u | 64u | 1u));
        q = p; settings_export(&q); assert(q.favorites.factory[15][30] == (128u | 64u | 1u));
        p = original; assert(settings_import(&p, sizeof p) == 1);
    }
    {   /* 1.2 the FX layer's key map (ui_layer.c fx_keys, favorites.factory[15][14..23], 16 x 5 bits, 0 = the key's
         * default): 0 in every older record; any bytes kept as saved (codes of a later firmware too), the bytes around
         * them untouched; twice the same */
        persist_t q;
        uint32_t i;
        p = original; p.magic = 0x50455233u;
        assert(settings_import(&p, sizeof p - sizeof p.favorites) == 2);
        for (i = 14; i < 24u; i++) assert(favorites.factory[15][i] == 0u);
        p = original;
        for (i = 14; i < 24u; i++) p.favorites.factory[15][i] = (uint8_t)(i * 37u + 5u);
        assert(settings_import(&p, sizeof p) == 1);
        for (i = 14; i < 24u; i++) assert(favorites.factory[15][i] == (uint8_t)(i * 37u + 5u));
        assert(favorites.factory[15][13] == original.favorites.factory[15][13] && favorites.factory[15][24] == original.favorites.factory[15][24]);
        memset(&q, 0, sizeof q); settings_export(&q); assert(!memcmp(&q.favorites, &p.favorites, sizeof q.favorites));
        assert(settings_import(&q, sizeof q) == 1);
        for (i = 14; i < 24u; i++) assert(favorites.factory[15][i] == (uint8_t)(i * 37u + 5u));
        p = original; assert(settings_import(&p, sizeof p) == 1);
    }
    {   /* 1.5 MIDI LEARN's map (midi_control.c, favorites.factory[14], no engine's): 0 = nothing learned in every older
         * record; kept as saved, byte for byte (an entry of a later firmware too), the rows around it untouched; an
         * export / import round trip and importing twice change nothing */
        persist_t q;
        uint32_t i;
        p = original; p.magic = 0x50455233u;
        assert(settings_import(&p, sizeof p - sizeof p.favorites) == 2);
        for (i = 0; i < 32u; i++) assert(favorites.factory[14][i] == 0u);
        p = original;
        for (i = 0; i < 32u; i++) p.favorites.factory[14][i] = (uint8_t)(i * 29u + 3u);
        assert(settings_import(&p, sizeof p) == 1);
        for (i = 0; i < 32u; i++) assert(favorites.factory[14][i] == (uint8_t)(i * 29u + 3u));
        assert(!memcmp(favorites.factory[13], original.favorites.factory[13], 32) &&
               !memcmp(favorites.factory[15], original.favorites.factory[15], 32));
        memset(&q, 0, sizeof q); settings_export(&q); assert(!memcmp(&q.favorites, &p.favorites, sizeof q.favorites));
        assert(settings_import(&q, sizeof q) == 1 && settings_import(&q, sizeof q) == 1);
        for (i = 0; i < 32u; i++) assert(favorites.factory[14][i] == (uint8_t)(i * 29u + 3u));
        p = original; assert(settings_import(&p, sizeof p) == 1);
    }
#endif
    assert(settings_import(&p, 3) == 0 && settings_import(&p, -1) == 0);
    assert(settings_import(&p, sizeof p - 1) == 0);
    assert(settings_import(&p, 0) == 0 && settings_import(&p, (int)sizeof p + 1) == 0);
    assert(settings_import(&p, (int)(8u + sizeof(panel_t) - 1u)) == 0);
    {   /* Legacy SETTINGS_MAGIC_OLD ("SET3") migration across all 20 old ids + out-of-range fallback */
        for (uint32_t k = 0u; k < 20u; k++) {
            settings.magic = SETTINGS_MAGIC_OLD;
            settings.palette = k;
            settings_init();
            assert(settings.magic == SETTINGS_MAGIC && settings.palette == UI_PALETTE_MIGRATE[k] &&
                   settings.palette < NPALETTES);
        }
        settings.magic = SETTINGS_MAGIC_OLD;
        settings.palette = 20u;
        settings_init();
        assert(settings.magic == SETTINGS_MAGIC && settings.palette == UI_DEFAULT_INDEX);
        settings.magic = 0xDEADBEEFu;
        settings.palette = 3u;
        settings.lowcut = 2u;
        settings_init();
        assert(settings.magic == SETTINGS_MAGIC && settings.palette == UI_DEFAULT_INDEX &&
               settings.lowcut == 0u && settings.zoom == 0u);
        p = original;
        assert(settings_import(&p, sizeof p) == 1);
        settings_init();
    }
#ifdef FELUCCA_FAVORITES
    {   /* Full favorites persistence round-trip (settings_export -> clear -> settings_import) */
        persist_t q, q2;
        p = original;
        assert(settings_import(&p, sizeof p) == 1);
        assert(favorite_set(0u, 7u, 1) == 1 && favorite_set(8u, 19u, 1) == 1);
        assert(favorite_set(NENGINES, 5u, 1) == 1);
        favorites.filter = 1u;
        settings_export(&q);
        memset(&favorites, 0, sizeof favorites);
        assert(!favorite_has(0u, 7u) && !favorite_has(8u, 19u) && !favorite_has(NENGINES, 5u) && !favorites.filter);
        assert(settings_import(&q, sizeof q) == 1);
        assert(favorite_has(0u, 7u) && favorite_has(8u, 19u) && favorite_has(8u, 0u) &&
               favorite_has(NENGINES, 5u) && favorite_has(NENGINES, 31u) && favorites.filter == 1u);
        settings_export(&q2);
        assert(memcmp(&q, &q2, sizeof q) == 0);
#if FELUCCA_UNLEASHED
        /* Unleashed ul_factory (engines 14..NENGINES-1), ext_hashes, and Unleashed prefs round-trip */
        assert(favorite_set(15u, 0u, 1) == 1 && favorite_set(15u, 127u, 1) == 1);
        assert(favorite_set(53u, 42u, 1) == 1 && favorite_set(NENGINES - 1u, 127u, 1) == 1);
        assert(favorite_set(15u, PRESET_INIT_SLOT, 1) == 0 && !favorite_has(15u, PRESET_INIT_SLOT));
        assert(favorite_ext_set("Surge/Leads/TitanLead", 1) == 1);
        assert(favorite_ext_set("SF2/Piano/Grand", 1) == 1);
        ul_list_cat = 7u;
        mw_default_mode = 2u;
        ul_preset_fx_mode = 1u;
        favorites.factory[ENGI_DIGITAL][28] = 0x05u; /* QR slots 0 & 2 valid */
        favorites.factory[ENGI_DIGITAL][31] = (uint8_t)(2u | 4u | 0x20u | 0x40u); /* fx_all_off, mknobs_off, takeover_join, voice_alloc, curve_pro=1 */
        favorites.factory[ENGI_DIGITAL][29] = 3u; /* NIGHT tone */
        settings_export(&q);
        memset(&favorites, 0, sizeof favorites);
        ul_curve_pro = 0u; fx_all_off = 0u; ul_mknobs_off = 0u;
        ul_takeover_join = 0u; ul_voice_alloc_active = 0u;
        mw_default_mode = 0u; ul_preset_fx_mode = 0u; ul_list_cat = 0u;
        qr_persist_tab = 0;
        assert(settings_import(&q, sizeof q) == 1);
        assert(qr_persist_tab == favorites.factory[ENGI_DIGITAL] &&
               (favorites.factory[ENGI_DIGITAL][28] & 0x0Fu) == 0x05u);
        assert(favorite_has(15u, 0u) && favorite_has(15u, 127u) &&
               favorite_has(53u, 42u) && favorite_has(NENGINES - 1u, 127u));
        assert(favorite_ext_has("SURGE/LEADS/TITANLEAD") && favorite_ext_has("sf2/piano/grand"));
        assert(ul_list_cat == 7u && mw_default_mode == 2u && ul_preset_fx_mode == 1u);
        assert(ul_curve_pro == 1u && fx_all_off == 1u && ul_mknobs_off == 1u &&
               ul_takeover_join == 1u && ul_voice_alloc_active == 1u && ux.tone == 2u);
        settings_export(&q2);
        assert(memcmp(&q, &q2, sizeof q) == 0);

        /* Unleashed old4_base migration (classic PER4 without ul_factory/ext_hashes) */
        {
            int sz_base = (int)(sizeof q - sizeof q.favorites.ul_factory - sizeof q.favorites.ext_hashes);
            q = original;
            q.favorites.factory[5][3] = 0x2Au;
            memset(q.favorites.ul_factory, 0xAA, sizeof q.favorites.ul_factory);
            memset(q.favorites.ext_hashes, 0x55, sizeof q.favorites.ext_hashes);
            assert(settings_import(&q, sz_base - 1) == 0 && settings_import(&q, sz_base + 1) == 0);
            assert(settings_import(&q, sz_base) == 2);
            assert(favorites.factory[5][3] == 0x2Au);
            for (uint32_t e = 0u; e < FAV_UL_ENGINES; e++)
                for (uint32_t b = 0u; b < 16u; b++)
                    assert(favorites.ul_factory[e][b] == 0u);
            for (uint32_t h = 0u; h < FAV_EXT_HASH_N; h++)
                assert(favorites.ext_hashes[h] == 0u);
        }

        /* Unleashed old4_66 migration (66-row ul_factory + ext_hashes shifted into 80-row struct) */
        {
            int sz_66 = (int)(sizeof q - (FAV_UL_ENGINES - 66u) * 16u);
            uint32_t h0 = 0x11223344u, h1 = 0x55667788u;
            q = original;
            q.favorites.ul_factory[0][0] = 0x3Cu;
            q.favorites.ul_factory[65][15] = 0xA5u;
            memset(((uint8_t *)q.favorites.ul_factory) + 66u * 16u, 0, sizeof q.favorites.ext_hashes);
            memcpy(((uint8_t *)q.favorites.ul_factory) + 66u * 16u, &h0, sizeof h0);
            memcpy(((uint8_t *)q.favorites.ul_factory) + 66u * 16u + sizeof h0, &h1, sizeof h1);
            assert(settings_import(&q, sz_66 - 1) == 0 && settings_import(&q, sz_66 + 1) == 0);
            assert(settings_import(&q, sz_66) == 2);
            assert(favorites.ul_factory[0][0] == 0x3Cu && favorites.ul_factory[65][15] == 0xA5u);
            for (uint32_t e = 66u; e < FAV_UL_ENGINES; e++)
                for (uint32_t b = 0u; b < 16u; b++)
                    assert(favorites.ul_factory[e][b] == 0u);
            assert(favorites.ext_hashes[0] == h0 && favorites.ext_hashes[1] == h1);
        }

        /* Unleashed sanitization: invalid LCD tone / preset FX mode / list cat / digital[29]=0 -> defaults */
        q = original;
        q.favorites.factory[ENGI_DIGITAL][29] = 0u;
        q.favorites.factory[ENGI_DIGITAL][28] = 0xC0u; /* ul_preset_fx_mode = 3 (invalid -> 0) */
        q.favorites.ul_factory[65][0] = 25u;           /* ul_list_cat = 25 (invalid -> 0) */
        assert(settings_import(&q, sizeof q) == 1);
        assert(favorites.factory[ENGI_DIGITAL][29] == 1u && ux.tone == 0u &&
               ul_preset_fx_mode == 0u && ul_list_cat == 0u);
#endif
        p = original;
        assert(settings_import(&p, sizeof p) == 1);
        settings_init();
    }
#endif
    puts("Settings: PER1/PER2/PER3/PER4 migration, palette ids, calibration, HOLD, LEDS, CLICK / COUNT-IN, the FX key map, MIDI LEARN's map, Unleashed palettes/favorites and independent feature preservation passed.");
}
