# Zero-to-Expert Sequencer Guide — Part 2: Phrases, Linear MIDI & Song Chain

## 1. `72` Factory Phrases + Custom `USR` Phrases (`GR_PATS`)
- Open **`SEQ > PHRASES`** to browse `72` genre phrases (`8` genres) in the native Core 50/50 split view.
- **`AUTO: OFF`** is default: tap **`PREVIEW`** to audition any phrase non-destructively (your track stays untouched until you press **`LOAD`**!).
- Use **`^` / `v`** buttons on the header to step through phrases cleanly without hijacking `PRST±`.
- **Save Your Own `USR` Phrases:** Build a groove on any track, then tap **`SV->USR`** (Core) or **`SAVE → USR`** (`DECK > SEQ/MIDI`). It persists to `/data/phrases/*.fpt` and loads instantly on reboot.

![SEQ PHRASES 50/50 Preview](../images/fw_phrases.png)

## 2. Full Linear MIDI Player (`MIDI LIB`, `MIDI MIX`, `MIDI>SEQ`)
- Drop `.mid` / `.midi` files into `Documents/FrankenLuccaWorkspace/data/midi/` (supports up to **`256` songs** sorted A–Z with live add/delete rescan, scrollbar, `PG UP`/`PG DN`, and `RESCAN`).
- **`MIDI LIB`:** Organize songs into playlists (`ALL`, `FAVS`, `LIVE 1..3`, `ROCK`, `ELECTRO`, `MICRO`). Studio `PLAY/PAUSE` and `STOP` control Linear MIDI seamlessly while active.
- **`MIDI MIX`:** Route each MIDI track to `T1..T8`, pick engines/presets, and use **`SOLO: EXCL`** (exclusive default) or **`MULTI`** soloing.
- **`MIDI>SEQ`:** Import directly to the 1024-step sequencer (`ALL`, `ACTIVE SOLO`, or `SEL -> TSEL`). If a song exceeds the step length limit at `1/16`, use `1/8` quantization or tap **`SPLIT -> SONG CHAIN`** (`op 92 sub 27`) to slice it across Song Chain sections automatically!

![MIDI LIB 800x600 Interface](../images/fw_midi_lib.png)
![MIDI MIX Routing & Solo](../images/fw_midi_mix.png)
![MIDI to SEQ Import & Split](../images/fw_midi_seq.png)

> Next: [Part 3 — Generative Engines, Tessera, FL-PAT & AI SEQ](seq_03_generative_tessera_flpat_ai_seq.md)
