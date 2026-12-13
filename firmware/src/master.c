/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments */
/* MASTER (#137): the pot read before the audio starts, so the first block plays at its level (it was 2048, about
 * 70 % of the knob, until the main loop's first read after the splash, then a 1/8-per-frame glide from mid-scale:
 * the keys, live from the audio ISR at once, sounded loud under the splash with the knob turned down).
 * master_knob: the pot x16, smoothed per UI frame (master_poll) */
static int32_t master_knob = 512 * 16;
#if FELUCCA_UNLEASHED
static int32_t master_sync_adc = -1;
#endif
static void master_poll(void)
{
#ifdef KT_ROWKEYS
    int32_t a = kt_adc_master();                        /* (1.8: the scan's, while it reads the keys) */
#else
    int32_t a = fm1_adc_read(FM1_ADC_MASTER);           /* (the host tests: no keytouch.c) */
#endif
    if (a >= 0) {
#if FELUCCA_UNLEASHED
        if (ul_master_pot_sync == 0) {
            /* Never allow a stale zero sync value to lock master muted indefinitely */
            ul_master_pot_sync = -1;
            master_sync_adc = -1;
        } else if (ul_master_pot_sync > 0) {
            if (master_sync_adc < 0)
                master_sync_adc = a;
            int32_t diff = a - master_sync_adc;
            if (diff < 0)
                diff = -diff;
            if (diff <= 12) {
                master_knob = (int32_t)ul_master_pot_sync * 16;
                song.master_q12 = master_of_pot((uint32_t)ul_master_pot_sync);
                return;
            }
            ul_master_pot_sync = -1;
            master_sync_adc = -1;
        }
#endif
        master_knob += (a * 16 - master_knob) / 8;
        song.master_q12 = master_of_pot((uint32_t)(master_knob / 16));
    }
}
/* power-on (main.c), before audio_init: the knob as it stands, no glide */
static void master_boot(void)
{
    uint32_t i;
    (void)fm1_adc_read(FM1_ADC_MASTER);                 /* (the first conversion after the pin setup: dropped) */
    for (i = 0; i < 3u; i++) {
        int32_t a = fm1_adc_read(FM1_ADC_MASTER);
        if (a >= 0) {
            master_knob = a * 16;
            song.master_q12 = master_of_pot((uint32_t)a);
            return;
        }
    }                                                   /* (no reading: felucca_init's level, the loop glides on) */
}
