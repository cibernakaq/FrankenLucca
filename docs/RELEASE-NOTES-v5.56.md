# FrankenLucca Unleashed `v5.56` — P0 CI & Quality Polish + Sequencer Wiring

**Release Date:** December 29, 2026  
**Paired Android Host:** **FrankenLucca Studio `5.5.10`** (`versionCode = 81`)

## Highlights
- **100% Green Strict Loudness & Core CI (`quiet_lu = 0`):** Surgical `+3.75 dB` per-preset loudness trim on `#48 POLY-600` preset `158` (`HARMONICA 2`, `-19.72 → -15.97 LUFS`) in `firmware/src/generated/preset_trim_lut.h`, turning `--profile dsp` (`28/28`) and GitHub Actions `Core CI` (`linux-x64-dsp-qa`) cleanly green.
- **Zero Near-Duplicate Presets Across All 73/73 Engines (`--profile diversity`):** Re-kitted `#10 DRUM` presets `23` (`GARAGE PUNCH KIT` → `DK_UL0 + 16 GARAGE`) and `30` (`NU METAL PICCOLO KIT` → `DK_UL0 + 28 INDUSTR`) to eliminate the last remaining `near_dup_pairs = 1` across the entire 3,473-preset factory catalog.
- **`SGEN_SIEVES` Ordered $\mathbb{Z}$ Traversal (`seq_gen_math.c` + `editor_gen.c`):** Added `SV_ORD_Z_ASC`, `SV_ORD_Z_DESC`, and `SV_ORD_Z_PEND` modes (preserving backward-compatible `SV_ORD_RAND` default) so Xenakis residual sieves traverse the true ordered integer space $S \subset [0, 12 \cdot \text{oct\_span})$ and retain non-octave $\operatorname{lcm}(m_1, m_2)$ periodicity.
- **Motion Lanes Pagination (`ED_CRV op 58`) & Non-Clobbering `op 94 sub 55`:**
  - `op 58 act=3/act=4` now honor optional 10-bit `baseStep` so pages `PG 1..64` write and clear without clobbering steps `0..15`.
  - `op 94 sub 55 act=1` treats `0x7F` as "keep unchanged" (preventing `SLEW ON` and `Aksak/FS2002` from overwriting each other) and supports full 8-bit `ul_seq_midi_out_mask` (Track 8 included).
- **Automated `P7` Pack Publishing (`tools/publish_releases.py`):** `frankenlucca-ai_pack-p7_symbolic_groove.zip` is now automatically verified, hashed into `SHA256SUMS.txt`, and attached to every Core GitHub Release.

## Verification (Desktop-Only)
- `--profile audit` / `quick` / `sbc` / `dsp` (`28/28`, `quiet_lu=0`, `hot_pre=0`, `sat=0`)
- `--profile diversity` (`73/73`, `low_div=0`, `near_dup_pairs=0`)
- `--profile clarity` (`73/73 flagged=0`) + refreshed `--profile bench`
- Native DAW Release (`VST3` / `CLAP` / `LV2` + `MTS-ESP` `CTest 4/4`) + Wasm `/demo/` (`emu: all ok`)
