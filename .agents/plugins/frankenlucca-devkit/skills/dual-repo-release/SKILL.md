---
name: dual-repo-release
description: >-
  Executes the 6-step release, metadata sync, GitHub Pages verification, and
  dual GitHub Release publishing checklist across cibernakaq/FrankenLucca and
  cibernakaq/FrankenLucca-Studio.
---

# Dual-Repo Release Workflow (`FrankenLucca` + `FrankenLucca-Studio`)

Use this skill whenever the user asks to prepare or publish a release across both repositories. Choose **`full`** mode for feature/minor releases, or **`patch`** mode only when the user explicitly requests skipping full manual/screenshot refreshes.

## All 6 Mandatory Steps

1. **Documentation, Tutorials & Showcase Website (`site/`)**
   - Update `README.md`, `docs/RELEASE-NOTES-v<ver>.md`, and (in `full` mode) `docs/MANUAL.md`, `docs/WORKSTATION-MANUAL.md`, and affected `docs/tutorials/`.
   - **Zero-Stale-Screenshot Refresh (`full` mode):** Recapture and visually verify **all** showcase surfaces (`tablet_ws_home.png`, `tablet_sound_lab.png`, `tablet_pads_4x4.png`, `tablet_vitalis_wt.png`, `tablet_studio_deck.png`, `daw_gui_studio.png`, `web_demo_ws_studio.png`), mirror to `site/assets/img/` and `RemoteFM1Android/docs/images/`, and update `site/index.html` (always running `python tools/sync_website_docs.py` for `#docs` / `AUTO-SYNC` blocks instead of hand-editing doc cards), `site/styles.css`, `site/app.js`.

2. **Synchronize In-App, Website Docs & Dual-Repo `About` Metadata**
   ```powershell
   python tools/sync_website_docs.py
   python tools/sync_github_about.py --target all --sync-in-app
   ```
   (Use `--local-only` when offline / without `gh` auth.)

3. **Verify Monotonic Version Locks**
   ```powershell
   python tools/check_versions.py --target all
   ```
   Confirms `versions.lock.json`, `firmware/src/felucca.c`, `app/build.gradle.kts`, and `README.md` match or advance monotonically.

4. **Commit, Push & Verify GitHub Pages**
   - Run `python tools/run_qa.py --profile dsp` and `sbc` first.
   - Commit and push clean changes to `origin/main` in **both** repos.
   - Verify `.github/workflows/pages.yml` deploys `https://cibernakaq.github.io/FrankenLucca/` cleanly.

5. **Publish Both GitHub Releases**
   ```powershell
   python tools/publish_releases.py --target all --dry-run
   python tools/publish_releases.py --target all
   ```
   Publishes `v<fw_ver>` on `cibernakaq/FrankenLucca` (native DAW bundle zip, surge/soundfont packs, `demo_sine.wasm`, `SHA256SUMS.txt`, release notes) and `v<host_ver>` on `cibernakaq/FrankenLucca-Studio` (`FrankenLuccaStudio-<host_ver>.apk`, `.sha256`, release notes).

6. **5 Promo Flyers & Bilingual Social Copy** (`full` mode)
   Invoke the **`promo-flyers-bilingual`** skill to generate the `5` `1080×1350` flyers and `promo_flyers_and_social_copy.md`.
