---
schema_version: 1
wo_id: WO-361.3
pr_id: PR-361
title: Document lean esp32dev profile, esp32dev_ota env, and OTA channel gap
complexity: standard
depends_on:
- WO-361.2
status: COMPLETED
allowed_files:
- docs/developer/performance-guide.md
- docs/developer/ota-update-system.md
- docs/developer/build-system.md
forbidden_files:
- platformio.ini
- .github/workflows/ci.yml
- scripts/deploy_release.py
- hardware/esp32dev/partitions.csv
required_skills:
- embedded-systems
- framework-expert
- pio-antigravity
verification_command: python3 scripts/doc_lint.py && python3 scripts/check_doc_cpp_samples.py
max_attempts: 5
max_structural_failures: 2
spec_hash: 43c8f448d8668037862bffe6a36575666fb336137555f687b14f57697ed8bbf7
completion:
  commit_sha: a62e05ddbcd4f29e85a499be286dfaa6b997180a
  receipt_id: null
  files_modified:
  - docs/developer/performance-guide.md
  - docs/developer/ota-update-system.md
  - docs/developer/build-system.md
  verification_summary: python3 scripts/doc_lint.py exited 0 (no warnings/errors); python3 scripts/check_doc_cpp_samples.py exited 0 (38 scanned files, 224 C++ blocks, 50 contracts PASSED, 42 samples PASSED, 132 SKIPPED, 0 FAILED in 9.78s); pa wo verify WO-361.3 flagged untracked sibling PA files so receipt_id is null.
---

# WO-361.3 — Document lean `esp32dev` profile, `esp32dev_ota` env, and OTA channel gap

## 1. Role & Objective

You are a Tier 3 Execution Worker (`pa-engineer`) implementing `WO-361.3` for `PR-361` (Issues `#361`, `#365`).
Update the three developer docs to accurately document:
1. The **lean `esp32dev` tuning profile** and CI app-slot size gate (`#361`).
2. The official **`[env:esp32dev_ota]`** environment and its exact `scripts/deploy_release.py` `validate_board_ids()` compatibility caveat (`#365`).
3. The current **release-channel gap** (default `"stable"` vs published `dev`/`beta` channels and missing `esp32dev` manifest asset) (`#365`).
4. Fix stale `partitions.esp32dev.csv` / `~1.2MB` references in the exact tables/snippets touched.

## 2. Strict Boundary Box & Constraints

- **Allowed files:** `docs/developer/performance-guide.md`, `docs/developer/ota-update-system.md`, `docs/developer/build-system.md`
- **Forbidden files:** All code/config/script files (`platformio.ini`, `.github/workflows/ci.yml`, `scripts/*`, `hardware/*`, etc.).
- **Truthfulness constraint:**
  - Do NOT fabricate measured binary sizes. Use the exact `esp32dev_ota` byte count / `% used` / free KB provided by the PA dispatch prompt (from `pio_build(environment: "esp32dev_ota")` + `scripts/check_firmware_size.py`), or if not provided, clearly note `1,456,128` bytes / `92.6%` (`114.0 KB` free) as the `#361` baseline on the `0x180000` (`1,572,864`-byte / 1.5 MiB) slot.
  - Do NOT claim `deploy_release.py --boards esp32dev_ota` works out of the box — explicitly document that `validate_board_ids()` (`scripts/deploy_release.py`) currently enforces `compiled_id == board_env_name` and aborts if an env name differs from its `-DBOARD_ID`.
  - Keep `OTAUpdateManager` default `"stable"` documented accurately (not changed).
  - Do NOT claim `hardware/esp32dev/partitions.csv` was resized (explicitly note resizing is a breaking layout migration and out of scope).
- **Lint cleanliness:** Avoid banned identifiers listed in `scripts/doc_lint.py` and keep any C++ code blocks valid (or mark illustrative non-standalone snippets with `// no-compile:`).
- **Follow git rules:** Never run `git push`, `git checkout`, `git switch`, `git branch`, `git rebase`, `git merge`, `gh pr *`, or `gh issue *`.

## 3. Line-Item Instructions

1. **`docs/developer/performance-guide.md`:**
   - In §8 **Flash Size Budgeting** → Partition Schemes by Variant table:
     - Update the `4 MB` / `ESP32 Classic` row to reference `hardware/esp32dev/partitions.csv` (`1.5 MiB` / `0x180000` = `1,572,864` bytes per OTA slot; `config` `0x40000`, `storage` `0x20000`, `coredump` `0x10000`).
     - Note `hardware/esp32s3nano/partitions.csv` accurately if needed (keep edits minimal and factual).
   - Add a **Lean `esp32dev` Tuning Profile (`#361`)** subsection inside §8 covering:
     - Baseline `WITH_OTA` footprint on `esp32dev` (exact measured bytes from PA dispatch prompt if provided, otherwise `#361` baseline `1,456,128 / 1,572,864` bytes = `92.6%`, `114.0 KB` free).
     - Automated app-slot check using `python3 scripts/check_firmware_size.py` (CI warns `> 85%`, fails `> 98%`).
     - Recommended tuning knobs in a concise table:
       - `CORE_DEBUG_LEVEL`: reduce from `3` (INFO) to `2` (WARN) or `1` (ERROR) to strip format strings and log calls.
       - TLS certificate bundle: keep `CONFIG_MBEDTLS_CERTIFICATE_BUNDLE=y` + `CONFIG_MBEDTLS_CERTIFICATE_BUNDLE_DEFAULT_CMN=y` (~16 KB, the actual framework default in `sdkconfig.defaults:234-235`) and avoid `DEFAULT_FULL` (~62 KB) on `esp32dev`. Explicitly warn **NOT** to set `CONFIG_MBEDTLS_CERTIFICATE_BUNDLE_DEFAULT_NONE=y` — `sdkconfig.defaults:232-233` documents an ESP-IDF CMake bug where `DEFAULT_NONE=y` prevents ALL managed component `.S` assembly files from being generated. Setting `CONFIG_MBEDTLS_CERTIFICATE_BUNDLE=n` saves ~16 KB only if manual CA pinning is used and nothing calls `esp_crt_bundle_attach()`. (Also fix the stale `DEFAULT_NONE` wording in `docs/developer/performance-guide.md` §4 lines 242 and 259-278 so the document does not contradict itself.)
       - U8G2 fonts: keep `-DU8G2_WITHOUT_FONT_ROTATION` / `-DU8G2_WITHOUT_UNICODE` and avoid linking unused large fonts.
       - Optional modules: drop `-D WITH_MCP`, `-D WITH_AUDIT`, or `-D WITH_HOMEASSISTANT` if not required by the consumer app.
       - Compiler flag: `-Os` (optimise for size).
     - Explicitly note that shrinking `config`/`storage` partitions in `hardware/esp32dev/partitions.csv` is **not** done here because it breaks existing device flash layouts.

2. **`docs/developer/build-system.md`:**
   - In §1 **PlatformIO Environments**:
     - Add `esp32dev_ota` row to the environments table (extends `esp32dev` with `-D WITH_OTA` and `OTAUpdateManager`, keeping `-DBOARD_ID=\"esp32dev\"` so manifest asset lookup matches — 8 chars < `kMaxBoardIdLen = 24`). Also briefly mention existing `esp32dev_ha`, `esp32s3nano_ble`, `esp32s3nano_ble_ota`, `crowpanel-128-rotary` if helpful without bloating the edit.
   - In §6 **Flash Size & Partition Schemes**:
     - Update the stale `partitions.esp32dev.csv` (`~1.2MB`) table row and INI snippet to `hardware/esp32dev/partitions.csv` (`1.5 MiB` / `0x180000` per OTA slot).
     - Add an **App-Slot Size Gate (`scripts/check_firmware_size.py`)** subsection showing both explicit (`--firmware` + `--partitions`) and PlatformIO (`--project-dir` + `--env`) usage, noting CI thresholds (`--warn-pct 85`, `--fail-pct 98`, `--github-annotations`).
     - Add brief cross-links to [Performance Guide §8 (Lean `esp32dev` Profile)](performance-guide.md#8-flash-size-budgeting) and [OTA Update System (Channel Gap & `esp32dev_ota`)](ota-update-system.md#43-channel-configuration).

3. **`docs/developer/ota-update-system.md`:**
   - In §4.3 **Channel Configuration**:
     - Add a clear `[!NOTE]` / `[!WARNING]` callout documenting the **current release-channel gap (`#365`)**:
       - `OTAUpdateManager` defaults to `"stable"` (retained pending maintainer policy decision).
       - Published releases in the releases repository currently provide `dev`/`beta` channels (and no `esp32dev` asset yet).
       - Fresh devices on default config log `Channel 'stable' not found in manifest (channels=%d) — no update for this channel` until switched via `POST /api/ota {"action": "setChannel", "channel": "dev"}` (or `"beta"`) or the Web Portal OTA tab, or until a `stable` release with an `esp32dev` asset is published.
   - In §8.2 **Board ID Injection**:
     - Add `[env:esp32dev_ota]` snippet (extending `env:esp32dev` with `-D WITH_OTA` and `OTAUpdateManager`, inheriting `-DBOARD_ID=\"esp32dev\"`).
     - Add a concise note documenting **`scripts/deploy_release.py` compatibility**: `validate_board_ids()` enforces `compiled_id == board_env_name` (`scripts/deploy_release.py`, verified by `test_repo_platformio_board_ids_match_env_names`), so running `deploy_release.py --boards esp32dev_ota` currently aborts because `[env:esp32dev_ota]` compiles with `-DBOARD_ID="esp32dev"`. `DEFAULT_BOARDS` remains `["esp32dev", "esp32s3nano"]` pending a maintainer decision on either an env-to-board-id mapping in `deploy_release.py` or a distinct `BOARD_ID`.
   - In §11.1 **Stage 1: GitHub Actions (CI)**:
     - Add `esp32dev_ota` to the listed `firmware-build` environments.
     - Mention the `scripts/check_firmware_size.py` CI step (`--warn-pct 85 --fail-pct 98 --github-annotations`).

## 4. Verification, Cryptographic Receipt & Issue Surfacing

1. Run: `python3 scripts/doc_lint.py && python3 scripts/check_doc_cpp_samples.py`
2. Verify both exit `0` with `0 FAILED`.
3. Commit only the three modified doc files on the current branch with message referencing `(WO-361.3, #361, #365)`.
4. Do **not** touch sibling untracked PA directories or pre-existing `.memory/` files. If `pa wo verify` flags untracked sibling PA files, record `receipt_id: null` honestly.
5. Update Part II of this `WORKORDER.md` (`status: COMPLETED`, `completion`, and `## Completion Report`) with exact commit SHA and verbatim verification outputs.

## Completion Report
<!-- Written by the Tier 3 Worker at task completion -->

### Summary
Updated the three allowed developer documentation files for `WO-361.3` (`#361`, `#365`):

- **`docs/developer/performance-guide.md`**
  - §4 (`Key sdkconfig Settings` & `Certificate Bundle Modes`): Replaced stale `CONFIG_MBEDTLS_CERTIFICATE_BUNDLE_DEFAULT_NONE=y` guidance with the actual framework default (`CONFIG_MBEDTLS_CERTIFICATE_BUNDLE=y` + `CONFIG_MBEDTLS_CERTIFICATE_BUNDLE_DEFAULT_CMN=y`, ~16 KB, `sdkconfig.defaults:234-235`), updated mode costs (`DEFAULT_CMN` ~16 KB, `DEFAULT_FULL` ~62 KB), warned **NOT** to set `DEFAULT_NONE=y` (ESP-IDF CMake `.S` bug, `sdkconfig.defaults:232-233`), and clarified `CONFIG_MBEDTLS_CERTIFICATE_BUNDLE=n` saves ~16 KB only if manual CA pinning is used and nothing calls `esp_crt_bundle_attach()`.
  - §8 (`Partition Schemes by Variant` & `Lean esp32dev Tuning Profile (#361)`): Updated the `4 MB` row and INI snippet to `hardware/esp32dev/partitions.csv` (`1.5 MiB` / `0x180000` = `1,572,864` B per OTA slot; `config` `0x40000`, `storage` `0x20000`, `coredump` `0x10000`) and updated the `16 MB` row to cite `hardware/esp32s3nano/partitions.csv` (`4.0 MiB` / `0x400000` per OTA slot). Added the Lean `esp32dev` Tuning Profile subsection with the exact PA-measured `esp32dev_ota` baseline (`RAM` `66,248` B, PlatformIO Flash summary `1,455,795` B, `firmware.bin` **`1,456,192` / `1,572,864` bytes**, **`92.6%` used, `113.9 KB` free**; prior `#361` baseline on `8ff36e65` was `1,456,128` B), the `scripts/check_firmware_size.py` command and verbatim output, the tuning knobs table, and an explicit note that resizing partitions is out of scope.
- **`docs/developer/build-system.md`**
  - §1 (`PlatformIO Environments`): Updated the environments table to include `esp32dev_ota` (extends `esp32dev` with `-D WITH_OTA` and `OTAUpdateManager`, keeps `-DBOARD_ID="esp32dev"` — 8 chars < `kMaxBoardIdLen = 24`) alongside the other repo environments (`esp32dev_ha`, `esp32s3nano_ble`, `esp32s3nano_ble_ota`, `crowpanel-128-rotary`), and fixed the stale `partitions.esp32dev.csv` reference on line 39.
  - §6 (`Flash Size & Partition Schemes`): Updated stale `partitions.esp32dev.csv` (`~1.2MB`) and `partitions.esp32s3nano.csv` references to `hardware/esp32dev/partitions.csv` (`1.5 MiB` / `0x180000`) and `hardware/esp32s3nano/partitions.csv` (`4.0 MiB` / `0x400000`). Added the `App-Slot Size Gate (scripts/check_firmware_size.py)` subsection showing explicit and PlatformIO auto-resolve modes, CI thresholds (`--warn-pct 85 --fail-pct 98 --github-annotations`), measured `esp32dev_ota` output, and cross-links to `performance-guide.md#8-flash-size-budgeting` and `ota-update-system.md#43-channel-configuration`.
- **`docs/developer/ota-update-system.md`**
  - §4.3 (`Channel Configuration`): Added `[!WARNING]` callout documenting the release-channel gap (`#365`), default `"stable"` retained pending maintainer policy decision, current `dev`/`beta` manifest channels (no `esp32dev` asset yet), and the exact warning log string from `modules/OTAUpdateManager/OTAUpdateManager.cpp:789,1111`: `Channel '%s' not found in manifest (channels=%d) — no update for this channel`.
  - §8.2 (`Board ID Injection`): Added `[env:esp32dev_ota]` snippet and documented the `scripts/deploy_release.py` `validate_board_ids()` compatibility caveat (`scripts/deploy_release.py:565-603`, `test_repo_platformio_board_ids_match_env_names`; `DEFAULT_BOARDS` remains `["esp32dev", "esp32s3nano"]`).
  - §11.1 (`Stage 1: GitHub Actions (CI)`): Added `esp32dev_ota` to the listed `firmware-build` environments and documented the `scripts/check_firmware_size.py --project-dir <dir> --env <env> --warn-pct 85 --fail-pct 98 --github-annotations` CI step.

### Verification Outputs (verbatim)

1. `python3 scripts/doc_lint.py; echo "EXIT=$?"`:
```text
EXIT=0
```

2. `python3 scripts/doc_lint.py && python3 scripts/check_doc_cpp_samples.py` (exit code `0`):
```text
======================================================================
ESP32 App Foundation — Documentation C++ Sample Checker
======================================================================
Scanned files:      38
Total C++ blocks:   224
Contracts verified: 50 PASSED
Samples verified:   42 PASSED
Skipped blocks:     132 SKIPPED
Failed blocks:      0 FAILED
Elapsed time:       9.78s
======================================================================
```

3. `pa wo verify WO-361.3` (exit code `1`):
```text
Error: Scope hygiene check failed for WO-361.3; modified or untracked files outside allowed_files: .agents/plugins/principal-architect-workspace/pr-361-esp32dev-size-gate-and-ota-profile/PROJECT.md, .agents/plugins/principal-architect-workspace/pr-362-tickable-names-and-budgets/PROJECT.md, .agents/plugins/principal-architect-workspace/pr-363-dx-and-log-noise/PROJECT.md, .agents/plugins/principal-architect-workspace/programme-esp32dev-hardening/PROGRAM.md
```
Untracked sibling PA files were left untouched; `receipt_id` is recorded as `null`.

### Commit Reference
- Doc changes commit: `a62e05ddbcd4f29e85a499be286dfaa6b997180a` (`docs(build,ota,perf): document lean esp32dev profile, esp32dev_ota env, and OTA channel gap (WO-361.3, #361, #365)`)
- Note: `git` trailer `PA-WorkOrder: WO-361.3` included.
