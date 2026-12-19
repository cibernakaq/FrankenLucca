---
trigger: glob
globs: **/*.kt, **/RemoteFM1Android/**
description: Thin Kotlin/Jetpack Compose Android host contract and flagship hardware UI rules for FrankenLucca Studio.
---

# FrankenLucca Studio — Kotlin/Compose Flagship Host Rules

- **Thin Host Contract:** Kotlin/Jetpack Compose handles only UI, touch ergonomics, Android USB/MIDI/Audio routing, SAF, and JNI (`native/rfmcore/`). Never duplicate DSP, filters, envelopes, LFOs, or sequencing logic in Kotlin.
- **Flagship Hardware Aesthetic (Iridium MK2 / Leviasynth / MiniFreak):**
  - Sole `WS` workstation (`1.50×` default display scale, `DECK` button, auto-enabling `T1..T8`).
  - Unobstructed **4:3** core framebuffer in both `WS` and `DECK` (zero black sidebars or overlapping controls inside the screen).
  - Floating deep-edit drawers in `DECK` (never flattened bottom strips).
  - Synchronized dark and light themes with high-contrast legible typography (including green/emerald accents on light surfaces).
- **Mod Wheel Non-Return Contract:** Never auto-return on finger release; reset strictly on `RST`, engine change, or preset change.
- **Verification & Release-Only Tablet Policy:** Use `compose-preview` and `android-device-hub`, run `.\gradlew.bat testDebugUnitTest` + `UiControlsExhaustiveTest`, and always finish physical tablet work via the `tablet-release-deploy` skill (signed Release APK, no `DEBUGGABLE`, no `.test` package, `States/` and `RemoteFM1/` preserved).
