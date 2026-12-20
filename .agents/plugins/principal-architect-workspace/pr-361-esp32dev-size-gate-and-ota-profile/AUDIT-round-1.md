---
schema_version: 1
pr_id: PR-361
github_pr: null
audit_round: 1
head_sha: 0f88ec9c30d4aceadba79f2668dca2e765c8ab93
auditor_harness: antigravity
verdict: APPROVED
findings:
- id: NON-BLOCKING-1
  axis: spec_alignment
  file_path: docs/developer/performance-guide.md
  line_range: L274-L274
  summary: CORE_DEBUG_LEVEL=3 (platformio.ini:32) controls Arduino log_* macros; ESP-IDF
    ESP_LOGI/ESP_LOGW compile-time stripping is controlled by CONFIG_LOG_MAXIMUM_LEVEL=3
    (sdkconfig.defaults:77). Clarify both knobs in a follow-up.
  remediation: Clarify both CORE_DEBUG_LEVEL (Arduino) and CONFIG_LOG_MAXIMUM_LEVEL
    (ESP-IDF) in a follow-up documentation edit.
- id: NON-BLOCKING-2
  axis: edge_cases
  file_path: scripts/check_firmware_size.py
  line_range: L349-L456
  summary: 'Minor parser strictness notes: parse_partition_size() accepts non-standard
    hex+suffix literals (e.g. 0x10K), find_app_slot() uses utf-8 rather than utf-8-sig,
    and resolve_env_paths() uses interpolation=None (all 15 current CI matrix envs
    use literal paths and resolve cleanly).'
  remediation: 'Optional hardening in a follow-up: tighten hex+suffix regex, use utf-8-sig
    for CSV decoding, and handle ${...} interpolation if future envs use it.'
---

<!-- pa:audit pr_id=PR-361 round=1 head_sha=0f88ec9c30d4aceadba79f2668dca2e765c8ab93 verdict=APPROVED blocking=0 major=0 minor=2 -->

# Cold-Firewall Audit — PR-361 (Round 1)

**Audit Verdict:** APPROVED (0 blocking, 2 non-blocking)


## 1. Audit Scorecard

- **PR:** `PR-361`
- **Round:** 1
- **Evaluated HEAD:** `0f88ec9c30d4aceadba79f2668dca2e765c8ab93`
- **Base Commit:** `482eb7c7` (`feat/pr-364-esp32dev-config-and-wifi-test`)
- **Harness:** `antigravity`
- **Verdict:** `APPROVED`

| Axis | Result | Summary |
| :--- | :--- | :--- |
| `spec_alignment` | PASS (1 minor) | All 3 Charter goals (`[env:esp32dev_ota]`, `scripts/check_firmware_size.py` + CI gate, lean/channel docs) and all 3 non-goals satisfied. Minor note on `CORE_DEBUG_LEVEL` vs `CONFIG_LOG_MAXIMUM_LEVEL`. |
| `invariants` | PASS | Stdlib-only size gate; canonical path resolution; `ota_0`/`app0`/`factory` priority; `esp32dev` `BOARD_ID` (8 chars < `kMaxBoardIdLen = 24`); `hardware/esp32dev/partitions.csv`, `OTAUpdateManager` `"stable"`, `deploy_release.py`, and `default_envs` all untouched. |
| `edge_cases` | PASS (1 minor) | Validates finite/non-negative/`warn <= fail <= 100` thresholds, inline `#` comments, malformed rows, missing files/sections, multi-level `extends` cycles, and `rc` accumulation in CI. Minor notes on `0x10K`, BOM, and `interpolation=None`. |
| `test_quality` | PASS | 50 unit tests in `scripts/tests/test_check_firmware_size.py` cover real behavior, exact boundary thresholds (`85.0%`, `92.6%`, `98.0%`, `99.2%`, `101.7%`), stdout/stderr annotation routing, error exit `2`, real `partitions.csv`, and `extends` cycles. Full suite: `283 passed in 2.22s`. |
| `scope_hygiene` | PASS | All 7 deliverable files are within `charter.allowed_modules` (plus 4 `pr-361-*` PA charter/WO files). Zero personal/internal identifiers or secrets in diff. Pre-existing untracked sibling PA dirs and `.memory/` edits are outside the PR commit range. |


## 2. Findings

### NON-BLOCKING-1 (minor, `spec_alignment`)
- **Location:** `docs/developer/performance-guide.md:274` (diff line 274 in the lean `esp32dev` table)
- **Detail:** States that reducing `CORE_DEBUG_LEVEL` from `3` (`INFO`) to `2` (`WARN`) or `1` (`ERROR`) "Strips `ESP_LOGI`/`ESP_LOGW` format strings and call sites". In this dual-framework build, `CORE_DEBUG_LEVEL=3` (`platformio.ini:32`) governs Arduino `log_*` macros, whereas `CONFIG_LOG_MAXIMUM_LEVEL=3` (`sdkconfig.defaults:77`) is the compile-time ceiling for ESP-IDF `ESP_LOGI`/`ESP_LOGW`. Mentioning both knobs would make the guidance exact.

### NON-BLOCKING-2 (minor, `edge_cases`)
- **Location:** `scripts/check_firmware_size.py:349,407,456`
- **Detail:** `parse_partition_size()` permits non-standard hex+suffix literals (e.g., `0x10K`, harmless); `find_app_slot()` opens CSV with `encoding="utf-8"` instead of `utf-8-sig`; `resolve_env_paths()` uses `interpolation=None` (so `${...}` in `board_build.partitions` would not expand). All 15 CI matrix envs use literal paths and resolve cleanly.


## 3. Specific Checklist & Verification Evidence (on `0f88ec9c30d4aceadba79f2668dca2e765c8ab93`)

1. **`hardware/esp32dev/partitions.csv` untouched:** Verified (`git diff 482eb7c7..0f88ec9c -- hardware/esp32dev/partitions.csv modules/OTAUpdateManager/ scripts/deploy_release.py` -> 0 lines).
2. **`OTAUpdateManager` default `"stable"` untouched:** Verified (0 diff lines in `modules/OTAUpdateManager/`; `"stable"` remains at `OTAUpdateManager.cpp:158,247` and `OTAUpdateManager.hpp:529`).
3. **`[env:esp32dev_ota]` keeps `-DBOARD_ID="esp32dev"` and `[platformio] default_envs` untouched:** Verified in `platformio.ini:20-21,90-97` (`default_envs = esp32dev, esp32s3nano`; `generate_manifest.detect_board_id_from_platformio("esp32dev_ota", "platformio.ini")` returns `"esp32dev"`, 8 chars < `kMaxBoardIdLen = 24` in `lib/OTAManifest/OTAManifest.hpp:37`).
4. **`scripts/deploy_release.py` parity caveat documented truthfully:** Verified in `docs/developer/ota-update-system.md` (states `validate_board_ids()` aborts in live mode and warns in `--dry-run`; confirmed directly via `dr.validate_board_ids(["esp32dev_ota"], dry_run=True/False)` -> warning in dry-run, `ERROR` + `sys.exit(1)` in live mode; `DEFAULT_BOARDS` remains `["esp32dev", "esp32s3nano"]`).
5. **`docs/developer/performance-guide.md` accurately reflects `sdkconfig.defaults:225-235`:** Verified — `DEFAULT_CMN=y` documented as default (`~16 KB` vs `~62 KB` for `DEFAULT_FULL`), explicit warning against `DEFAULT_NONE=y` citing the ESP-IDF CMake `.S` bug at `sdkconfig.defaults:232-233`.
6. **`docs/developer/ota-update-system.md` uses exact log string:** Verified byte-for-byte match against `modules/OTAUpdateManager/OTAUpdateManager.cpp:789,1111`: `Channel '%s' not found in manifest (channels=%d) — no update for this channel`.
7. **`.github/workflows/ci.yml` valid YAML, matrix & `rc` accumulation:** Verified via `ruby -ryaml` (`YAML OK: ["lint-and-secrets", "web-tests", "native-tests", "firmware-build"]`). `root-esp32` includes `esp32dev esp32dev_ha esp32dev_ota`. `Check firmware app-slot size` runs with `set -uo pipefail`, `rc=0`, `--warn-pct 85 --fail-pct 98 --github-annotations || rc=$?`, `exit "$rc"`. All 15 matrix `(dir, env)` pairs verified to resolve cleanly via `resolve_env_paths()` + `find_app_slot()`.
8. **Scope & `allowed_modules`:** Verified via `git diff --name-status 482eb7c7..0f88ec9c`: `.github/workflows/ci.yml`, `docs/developer/build-system.md`, `docs/developer/ota-update-system.md`, `docs/developer/performance-guide.md`, `platformio.ini`, `scripts/check_firmware_size.py`, `scripts/tests/test_check_firmware_size.py` (all in `charter.allowed_modules`), plus `pr-361-esp32dev-size-gate-and-ota-profile/` PA docs. Privacy/identifier scan returned 0 matches.
9. **Verification floor (all exited `0`):**
   - `python3 scripts/check_newlib_printf.py`: `OK (0 violations)`
   - `python3.13 -m pytest scripts/tests/ -q`: `283 passed in 2.22s`
   - `python3 scripts/doc_lint.py`: exit `0`
   - `python3 scripts/check_doc_cpp_samples.py`: `38` files, `50` contracts passed, `42` samples passed, `132` skipped, `0` failed
   - Live check: `python3 scripts/check_firmware_size.py --project-dir . --env esp32dev_ota --warn-pct 85 --fail-pct 98 --github-annotations` -> exit `0`, `[WARNING] esp32dev_ota: 1456192 / 1572864 bytes (92.6% used, 113.9 KB free) [slot app0/ota_0, warn > 85.0%]` (exact match to docs and `.pio/build/esp32dev_ota/firmware.bin`).
   - Note: `ruff` is not installed in this environment.
   - Note: `pa wo verify` `receipt_id: null` is confirmed to stem from pre-existing untracked sibling PA directories (`pr-362-*`, `pr-363-*`, `programme-esp32dev-hardening/`) and `.memory/` edits, not from `PR-361`'s committed diff.
