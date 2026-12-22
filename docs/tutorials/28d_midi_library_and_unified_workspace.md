# Tutorial 28d — MIDI Library Manager (`SEQ › 9D`) & Unified Workspace Onboarding (Persistent Library)

## 1. Portable MIDI Library Manager (Non-Destructive Linear Playback)
Selecting a `.mid` file in `/data/midi/` no longer overwrites your active 1024-step sequence. Instead, FrankenLucca provides a full portable MIDI Library Manager (`ul_midi_lib.c`) available natively inside **`FAM_SEQ` Group 9D** (works identically on Android, VST3/CLAP/LV2, Linux ARM64 SBC, and WebAssembly) and mirrored in FrankenLucca Studio under **`DECK → DRAWERS ↗ → MIDI LIB`**:

- **`MIDI LIB` (Page 1):** Switch between `ALL` and 7 editable playlists (`FAVS`, `LIVE 1..6`, `ROCK`, `ELECTRO`, `MICRO`, persisted in `/data/midi/_lists.flm`), reorder songs (`MOVE UP/DN`), and control full transport (`PLAY`, `PAUSE` resuming from exact tick, `STOP`, `LOOP`, `AUTO-NEXT`).
- **`MIDI MIX` (Page 2):** Route each logical MIDI source `S1..S16` to `T1..T8`, `GM BUS`, or `OFF`, assign **any of the 73 engines + preset**, configure Mute/Solo/Transpose, and persist the song's exact orchestration in `/data/midi/<song>.fmr`.
- **`MIDI>SEQ` (Page 3):** Export any song *on demand* into the 1024-step sequencer (`BAR A..B`, quantize `1/4`, `1/8`, `1/16`, `1/32`).

## 2. First-Run Unified Workspace Folder (`RemoteFM1Android`)
On a fresh install, FrankenLucca Studio now presents a one-time **`Choose Your Workspace Folder`** dialog offering two clean, Android 15/16 Scoped-Storage-compliant options:

- **Choose Folder… (SAF — Recommended):** Pick any folder in `Documents/` or external storage via `ACTION_OPEN_DOCUMENT_TREE` with persisted read/write access.
- **Use Recommended Default Folder:** One-tap zero-permission setup at `Android/data/org.frankenlucca.studio/files/FrankenLuccaWorkspace/`.

Both modes organize everything under a single unified tree:
```text
<Workspace Root>/
  ├── States/          # Automatic session mirror
  ├── Backups/         # Full .zip archives
  ├── Config/          # Themes, skins & MIDI maps
  └── RemoteFM1/data/  # Core C FS: projects, patterns, songs, midi, presets, tunings, samples, wavetables, soundfonts
```

Switching folders later in **`Settings › Workspace & Storage`** copies existing files **non-destructively** into the new workspace without deleting the source. Upgraded users with an existing SAF folder and automated instrumentation tests skip the onboarding dialog automatically.
