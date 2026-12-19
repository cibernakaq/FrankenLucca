---
name: studio-flagship-ui
description: >-
  Guides designing, refining, and testing Kotlin/Jetpack Compose UI in
  FrankenLucca Studio (RemoteFM1Android) to match flagship hardware synth
  ergonomics, high-contrast light/dark themes, and exhaustive control tests.
---

# FrankenLucca Studio — Flagship Hardware UI

Use this skill whenever editing Kotlin/Compose views, themes, drawers, touch surfaces, or MIDI/wheel controls in `RemoteFM1Android`.

## Design Standards (Hardware Flagship Aesthetic)
- **Inspiration:** Waldorf Iridium MK2, ASM Leviasynth, and Arturia MiniFreak — clean dark obsidian/anodized surfaces, crisp light-theme parity, tactile rotary encoders, subtle section color-coding, generous readable typography.
- **Unobstructed 4:3 Screen:** Keep the rendered `FrankenLucca Unleashed` display area unobstructed in both `WS` (`1.50×` default scale) and `DECK` modes, with zero black letterboxing bars.
- **Floating Deep Drawers:** Complex parameter groups in `DECK` open in floating/overlay drawers rather than flattened bottom strips.
- **Theme Synchronization:** Every `DECK` tab and drawer consumes the active `WS` theme tokens. Check contrast on **both** dark and light themes (especially green/emerald labels on light surfaces).
- **Thin Host Rule:** Zero DSP or sequencer logic in Kotlin. Read/write parameters solely via the native JNI bridge (`native/rfmcore/`).
- **Mod Wheel Non-Return Contract:** Mod Wheel must **not** auto-return on finger release; reset strictly on `RST`, engine change, or preset change.

## Iterative Verification Loop
1. **Fast Visual Check:** Use the `compose-preview` sidecar (`android preview render`) on changed `@Preview` composables before building a full APK.
2. **Unit Tests:** Run from `RemoteFM1Android`:
   ```powershell
   .\gradlew.bat testDebugUnitTest
   ```
3. **Exhaustive UI Controls Regression:** Maintain and run `UiControlsExhaustiveTest` covering `WS`, `PADS`, `LAB`/`DECK` (6-tab hardware Studio Deck), Pitch/Mod wheels, `MUTATE` configurator, `ARP->STEP`, `Linear MIDI Track Player`, and `Settings` (`800×600` Diagnostics).
4. **Live Tablet Inspection:** Use `android-device-hub` (`android layout`, `android screen`) when checking rendered layout on `OPD2514`.
5. **Post-Test Release Policy:** After any `connectedDebugAndroidTest` run, immediately invoke the **`tablet-release-deploy`** skill so `OPD2514` never keeps a `DEBUGGABLE` build.
