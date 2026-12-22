/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Felucca Unleashed Contributors
 * Lote 03 Spice & Dice Sequencer Note Mutator (included in seq.c after scale_snap). */
#ifndef UNLEASHED_UL_SPICE_C
#define UNLEASHED_UL_SPICE_C

static void ul_spice_apply(uint32_t ti, uint32_t step_idx, uint32_t note_idx,
                           track_t *t, uint32_t *note_io, uint32_t *vel_io)
{
    ti %= NTRK;
    const ul_spice_t *sp = &ul_spice_cfg[ti];
    int32_t eff = clamp((int32_t)sp->spice + (int32_t)ul_spice_mod_off[ti], 0, 100);
    if (eff <= 0) return;
    uint32_t s = (uint32_t)eff;
    uint32_t h = ul_hash32(sp->dice_seed, step_idx, (note_idx << 4) | (ti & 7u));
    int32_t n = (int32_t)(*note_io);

    if ((h & 127u) < (s * 96u) / 100u) {
        int32_t rg = 1 + (int32_t)(s * 6u / 100u);
        int32_t off = (int32_t)((h >> 7) % (uint32_t)(2 * rg + 1)) - rg;
        n = clamp(scale_snap(t, n + off), 12, 115);
    }
    if (((h >> 13) & 127u) < (s * 50u) / 100u) {
        int32_t oct = ((h >> 20) & 1u) ? 12 : -12;
        n = clamp(n + oct, 12, 115);
    }
    int32_t dv = ((int32_t)((h >> 21) & 63u) - 32) * (int32_t)s / 100;
    *note_io = (uint32_t)clamp(n, 0, 127);
    *vel_io = (uint32_t)clamp((int32_t)(*vel_io) + dv, 15, 127);
}

#endif /* UNLEASHED_UL_SPICE_C */
