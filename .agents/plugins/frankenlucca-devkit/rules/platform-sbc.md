---
trigger: glob
globs: **/platform/**, **/cmake/**, **/CMakePresets.json
description: Portable HAL (fl_hal.h), multi-core pool (fl_mc_posix.h), and ARM64 Linux SBC cross-compilation rules.
---

# `platform/` & `cmake/` — Portable HAL & ARM64 SBC Rules

- Implement host integrations (Android NDK `RFMEngine.cpp`, Linux ARM64 SBC Raspberry Pi 5 / RK3588, native DAW `VST3`/`CLAP`/`LV2`, and Wasm `/demo/`) strictly against `platform/fl_hal.h` and `platform/fl_mc_posix.h`.
- Keep `platform/` free of UI framework dependencies (no Compose, no Qt, no Android Views).
- `platform/CMakeLists.txt` enforces `-Wall -Wextra -Werror` (GCC/Clang) and `/W4 /WX` (MSVC) in strict C11 mode. All changes must compile with **zero warnings** on Windows x64, Linux x64, and `aarch64` (`-O3 -mcpu=cortex-a76`).
- Always verify with `python tools/run_qa.py --profile sbc` (runs header-leak scan, RT-audio scan, `fl_sbc_stub_self_test`, local ARM64 Cortex-A76 NEON codegen check, and version locks).
