---
name: tablet-release-deploy
description: >-
  Deploys the signed Release APK of FrankenLucca Studio and companion Data Packs
  to a connected physical Android test tablet (e.g. OPD2514 / 1b0f0788) while
  removing debug/test APKs and preserving user state folders.
---

# Tablet Release Deployment (Release-Only Policy)

Use this skill whenever finishing Android work or after running `connectedDebugAndroidTest` on a physical tablet.

## Automated Script
Run from `RemoteFM1Android` or pass paths explicitly:
```powershell
powershell -ExecutionPolicy Bypass -File "C:\Users\leonh\Desktop\Professional\Software Projects\Felucca Unleashed\.agents\plugins\frankenlucca-devkit\skills\tablet-release-deploy\scripts\deploy_tablet_release.ps1"
```

Optional flags:
- `-Serial 1b0f0788` (defaults to auto-detecting the first connected device)
- `-SkipBuild` (re-installs existing `build/release/FrankenLuccaStudio-*.apk`)
- `-SkipPacks` (skips pushing companion Data Packs)

## Manual Checklist / What the Script Verifies
1. Removes `org.frankenlucca.studio.test` and any `DEBUGGABLE` `org.frankenlucca.studio` install.
2. Runs `.\gradlew.bat releaseApk` to build `build/release/FrankenLuccaStudio-<versionName>.apk` (embedding `arm64-v8a` `fm1core_frankenlucca` float32 engine).
3. Installs the signed Release APK via `adb install -r`.
4. Verifies `adb shell dumpsys package org.frankenlucca.studio` reports target `versionName` / `versionCode` and **no** `DEBUGGABLE` flag.
5. Pushes shipped Data Packs (`felucca_unleashed-surge_data_pack.zip`, `felucca_unleashed-soundfont_pack.zip`, and any expansion packs if present) to `/sdcard/Documents/felucca_unleashed/` and `/sdcard/Download/` **without touching** `States/` or `RemoteFM1/`.
