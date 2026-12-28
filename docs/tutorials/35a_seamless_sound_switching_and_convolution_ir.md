# Tutorial 35a — Seamless Sound Switching (`SSS`) & `UPOLS` Convolution IRs (`USR1..USR4`)

> **Prev:** [34d — `MOSAIC` 16D, `NPU Forge v2` & `HOA2` DAW](34d_mosaic_perceptual_npu_forge_v2_and_hoa2_daw.md) | **Hub:** [MANUAL.md](../MANUAL.md) | **Next →** [35b — Global Voice `FLAVOUR` & Per-Note Locks](35b_voice_flavour_and_per_note_locks.md)

Live performance demands two studio essentials: **changing presets without cutting off ringing notes (`SSS`)**, and **placing synthetic or physical instruments inside real acoustic rooms and wooden bodies (`IT_CONVL` `UPOLS` NEON)**.

---

## 1. Seamless Sound Switching (`SSS` — 250 ms Cosine² Tails)

Whenever **`SSS: ON`** (enabled by default; persisted in `.f12` `FLVK`):
- Before loading a new preset on any track `T1..T8` that currently has an **active voice**, the core snapshots the outgoing stereo tail inside `ul_sss_tail.h` (static `.pool`, zero heap). A live-voice gate (`ui.c:2353`) skips capture on idle or stopped tracks so silent resets never leave ghost tails on the next note.
- While the new preset starts instantly with zero latency, the previous preset's tail fades smoothly across **~250 ms** using an equal-power **$\cos^2(\frac{\pi t}{2})$** curve and a 1-pole handoff smoother (zero clicks), leaving global `DELAY`/`REVERB` sends untouched.
- **Toggle:** In Android `DECK > MOD`, tap **`SSS: ON / OFF`** inside the **`VOICE FLAVOUR · PER-NOTE LOCKS · SSS`** card (`ED_CRV op 94 sub 70`), or press `RST` to restore neutral patch defaults.

---

## 2. Upgraded `IT_CONVL` — `UPOLS` NEON Partitioned Convolution (`USR1..USR4`)

`IT_CONVL` (insert slot `#47`) now runs a pure-C11 + **`fl_simd.h` NEON** **Uniformly Partitioned Overlap-Save (`UPOLS`)** convolution engine (`B = 256` samples/partition, `N = 512` radix-2 FFT, RMS energy-normalized at `44.1 kHz` — see *Gardner 1995* & *Wefers 2015* in [ENGINE_ACADEMIC_REFERENCES.md](../ENGINE_ACADEMIC_REFERENCES.md)):

| IR Slot | Name | Acoustic Character |
| :--- | :--- | :--- |
| `0..7` | `HALL`, `PLATE`, `SPRING`, **`CHARCAB`**, `STUDIO`, `CATHED`, `CHAMBR`, `TAPERM` | 8 calibrated factory IRs (`CHARCAB` models an Electro-Charango wooden body cavity!) |
| `8..11` | **`USR1` .. `USR4`** | 4 user `.wav` IR slots (mono `16/24-bit PCM` or `32-bit float`, up to `65,536` samples @ `44.1 kHz`) |

### Loading Your Own `.wav` Impulse Response
1. Open **`DECK > FX`** inside **`FX ROUTING & 60-INSERT SELECTOR`**.
2. Set `INS #` to **`47`** (`IT_CONVL`) on your chosen insert slot (`INS 1..3`).
3. Tap one of **`U1..U4`**, then tap **`LOAD .WAV`**.
4. Pick any room, spring tank, guitar cabinet, or charango body `.wav` IR via Android SAF. Studio copies it to `Documents/FrankenLuccaWorkspace/data/irs/` and fires **`ED_CRV op 94 sub 69`** to partition it live on the Core.
5. Your selected IR index persists across reloads inside the `.f12` **`IRCV`** chunk.

> **Prev:** [34d — `MOSAIC` 16D, `NPU Forge v2` & `HOA2` DAW](34d_mosaic_perceptual_npu_forge_v2_and_hoa2_daw.md) | **Hub:** [MANUAL.md](../MANUAL.md) | **Next →** [35b — Global Voice `FLAVOUR` & Per-Note Locks](35b_voice_flavour_and_per_note_locks.md)
