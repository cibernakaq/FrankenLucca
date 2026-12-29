# FrankenLucca Unleashed `v5.52` — Release Notes

**Release Date:** 2026-12-28
**Paired Android Host:** [FrankenLucca Studio `5.5.3` (`versionCode = 74`)](https://github.com/cibernakaq/FrankenLucca-Studio/releases/tag/v5.5.3)

## Highlights
- **Live FX & Master Telemetry (`ED_CRV op 112 sub 13` — `GET_FX_MASTER_TELEM`):** Streams lock-free 7-bit telemetry for `#61 IT_DYNEQ` (8-band gain reduction `0..-12 dB` + active band bitmask), `#60 IT_DISPR` parameters (`FREQ`/`PNCH`/`STAG`), and Master **ITU-R BS.1770-4 49-tap 4× FIR True-Peak (`dBTP`)**, `LUFS M`, and limiter `GR dB`.
- **Native `800×600` LCD FX Visualizers (`ui_crv.c`):** Added real-time rendering inside `INSERT 1..3` for `#60 IT_DISPR` (48-pt analytical group-delay curve $\tau(\omega)$ in `ms` with peak & stage readout) and `#61 IT_DYNEQ` (8 hanging gain-reduction bars), plus fixed `ins_desc(ty, k)` parameter labels across all 61 active inserts on the HD panel.
- **Universal Quick-Jump Core Protocol (`ED_CRV op 112 sub 14`):** Supports `act=0` direct `JUMP_PAGE(pi)` with instant redraw and `act=1` `LIST_VISIBLE_PAGES(trk, fam)` so hosts can jump to any of the `185` Core LCD pages in 1 tap.
- **Roadmap Updated (`docs/ROADMAP.md`):** Documented `v5.52` / `5.5.3`, kept Tier B/C structural rename deferred for local PC, and placed macOS Universal2 / `AUv2` in Horizon 4 (far horizon, post-Raspberry Pi 5 SBC).
- **Zero DSP Changes:** Bit-identical synthesis and loudness balance vs `v5.51`.

## Verified Desktop QA Matrix (100% Desktop-Only Mode)
- `audit` (`12/12`), `quick` (`11/11`), `sbc` (`6/6`), `clarity` (`73/73 flagged=0`), `dsp` (`28/28`, `hot_pre=0`), Native DAW Release (`CTest 4/4`), WebAssembly `/demo/` (`emu: all ok`), and GitHub Actions Linux CI + Pages green.
