---
schema_version: 1
charter:
  pr_id: PR-361
  programme_id: prog-esp32dev-hardening
  slug: pr-361-esp32dev-size-gate-and-ota-profile
  title: 'feat(build,ci,ota): add CI app-slot size gate, official esp32dev_ota env,
    and lean/channel docs (Resolves #361, #365)'
  branch: feat/pr-361-esp32dev-size-gate-and-ota-profile
  base_branch: feat/pr-364-esp32dev-config-and-wifi-test
  depends_on:
  - PR-364
  allowed_modules:
  - platformio.ini
  - hardware/esp32dev/
  - .github/workflows/ci.yml
  - scripts/deploy_release.py
  - scripts/tests/
  - scripts/check_firmware_size.py
  - docs/developer/performance-guide.md
  - docs/developer/ota-update-system.md
  - docs/developer/build-system.md
  required_skills:
  - embedded-systems
  - framework-expert
  - pio-antigravity
  verification_floor:
  - python3 scripts/check_newlib_printf.py && python3.13 -m pytest scripts/tests/
    && python3 scripts/doc_lint.py && python3 scripts/check_doc_cpp_samples.py
  charter_locked: true
  charter_hash: b34d2e43ea20636610b6588e41047be60004315cdafabf3aba6964293c338782
status: APPROVED
approved_at: '2026-12-20T09:56:21.560183Z'
github_pr: null
work_orders:
- id: WO-361.1
  slug: wo1-size-gate-script
  title: Add scripts/check_firmware_size.py app-slot size gate and unit tests
  complexity: standard
  status: COMPLETED
  attempts: 1
  commit_sha: eb40b86fd722337288de49baf278f3149d40d4c6
- id: WO-361.2
  slug: wo2-esp32dev-ota-env-and-ci
  title: Add [env:esp32dev_ota] to platformio.ini and wire CI matrix + size gate
  complexity: standard
  status: COMPLETED
  attempts: 1
  commit_sha: 4ac92995a0c325e4f6e9d25f7621c101e730ddc2
- id: WO-361.3
  slug: wo3-docs-lean-and-ota-channel
  title: Document lean esp32dev profile, esp32dev_ota env, and OTA channel gap
  complexity: standard
  status: COMPLETED
  attempts: 1
  commit_sha: b32bf6a7694925debd96e4a30f0751e0953e17cf
- id: WO-361.4
  slug: wo4-ci-size-gate-fix
  title: Run check_firmware_size.py inside CI build loop and cap esp32dev_all_on fail
    threshold at 100%
  complexity: standard
  status: PENDING
  attempts: 0
  commit_sha: null
---

# PR-361 — feat(build,ci,ota): add CI app-slot size gate, official esp32dev_ota env, and lean/channel docs (Resolves #361, #365)

## 1. PR Charter: Scope, Goals, & Non-Goals

**Issues Resolved:** `#361` (`WITH_OTA` app binary uses 92% of 1.5 MiB slot on `esp32dev`), `#365` (no OTA path for `esp32dev`: no `WITH_OTA` env, no manifest asset, no `stable` channel).

### Goals
1. **Official `[env:esp32dev_ota]` environment (`#365`):**
   - Add `[env:esp32dev_ota]` in `platformio.ini` extending `env:esp32dev` with `-D WITH_OTA` and `OTAUpdateManager` in `lib_deps` (keeping `BOARD_ID=\"esp32dev\"` so manifest asset lookup matches — note length is 8 chars, well under `kMaxBoardIdLen = 24`).
   - Wire `esp32dev_ota` into `.github/workflows/ci.yml` `root-esp32` matrix so CI continuously verifies OTA compiles on no-PSRAM `esp32dev`.
   - Verify `scripts/deploy_release.py` `--boards` / `validate_board_ids()` compatibility (`DEFAULT_BOARDS` / docs note).
2. **CI firmware app-slot size gate (`#361`):**
   - Add a lightweight Python script `scripts/check_firmware_size.py` (with unit tests in `scripts/tests/test_check_firmware_size.py`) that parses PlatformIO's `partitions.csv` to compute the `ota_0`/`app0` slot size, reads `firmware.bin` size, prints `% used` and free KB, emits a **warning** above `--warn-pct` (default `85%`) and optionally **fails** above `--fail-pct` (default `98%` — safe headroom above current ~92.6% `esp32dev_ota` build).
   - Wire `scripts/check_firmware_size.py` into `.github/workflows/ci.yml` `firmware-build` job as a non-breaking visibility step (warning at >85%, failing only at >98%).
3. **Documentation (`#361` & `#365`):**
   - Document a "lean `esp32dev`" tuning profile in `docs/developer/performance-guide.md` and `docs/developer/build-system.md` (debug log level, cert bundle choices, unused U8G2 fonts, optional MCP).
   - Document the `esp32dev_ota` build env and the current release-channel gap (default `"stable"` vs published `dev`/`beta` channels) in `docs/developer/ota-update-system.md` and `docs/developer/build-system.md`.

### Non-Goals
- Do NOT resize `hardware/esp32dev/partitions.csv` (breaking layout migration for existing devices).
- Do NOT push binaries or edit the external `cblabs-org/esp32-app-foundation-releases` repository.
- Do NOT change `OTAUpdateManager`'s default `"stable"` channel silently (policy decision for the maintainer before publishing a `stable` release).

## 2. Architectural Requirements, Cross-PR Interfaces, & Required Skills/Tools

- **Stacked dependency:** Base branch is `feat/pr-364-esp32dev-config-and-wifi-test` (`PR-364`), because both touch `platformio.ini` and `hardware/esp32dev/`.
- **Build verification:** Run `pio_build(environment: "esp32dev_ota")` via MCP tool, run `python3 scripts/check_firmware_size.py` against `.pio/build/esp32dev_ota/firmware.bin` and `hardware/esp32dev/partitions.csv`, and report exact bytes / `% used`!
- **Note on `deploy_release.py`:** Keep `scripts/deploy_release.py` unit tests green (`python3.13 -m pytest scripts/tests/`).
- **Required skills for WOs:** `embedded-systems`, `framework-expert`, `pio-antigravity`.

## 3. Implementation Plan & Work Order Breakdown

### Execution Graph (Sequential, Single-Writer Boundaries)
1. **`WO-361.1` (`wo1-size-gate-script`, `standard`)** — Add stdlib-only `scripts/check_firmware_size.py` (parses `partitions.csv` for `ota_0`/`app0`/`factory`, supports both explicit `--firmware`/`--partitions` and `--project-dir`/`--env` with `extends` inheritance, emits OK/WARNING/FAIL with `--warn-pct 85` / `--fail-pct 98` and optional `--github-annotations`) plus unit tests in `scripts/tests/test_check_firmware_size.py`.
2. **`WO-361.2` (`wo2-esp32dev-ota-env-and-ci`, `standard`, depends on `WO-361.1`)** — Add `[env:esp32dev_ota]` to `platformio.ini` (extending `env:esp32dev` with `-D WITH_OTA` and `OTAUpdateManager`, inheriting `-DBOARD_ID=\"esp32dev\"`), add `esp32dev_ota` to the CI `root-esp32` matrix, and wire `scripts/check_firmware_size.py` into `.github/workflows/ci.yml` `firmware-build` as a non-breaking visibility step (warn > 85%, fail > 98%).
   - *PA Gate between WO-361.2 and WO-361.3:* Run `pio_build(environment: "esp32dev_ota")` via MCP tool (compile-only, no flash) and execute `python3 scripts/check_firmware_size.py` against `.pio/build/esp32dev_ota/firmware.bin` and `hardware/esp32dev/partitions.csv` to capture exact measured bytes, `% used`, and free KB.
3. **`WO-361.3` (`wo3-docs-lean-and-ota-channel`, `standard`, depends on `WO-361.2`)** — Update `docs/developer/performance-guide.md`, `docs/developer/build-system.md`, and `docs/developer/ota-update-system.md` with the lean `esp32dev` tuning profile, the `[env:esp32dev_ota]` environment, the CI size gate, the measured `esp32dev_ota` baseline, the `scripts/deploy_release.py` `validate_board_ids()` compatibility finding, and the current `"stable"` vs `dev`/`beta` release-channel gap (fixing stale `partitions.esp32dev.csv` / `~1.2MB` references in touched sections).

### Notable Pre-Implementation Finding (`deploy_release.py` Parity Check)
- `scripts/deploy_release.py` `validate_board_ids()` (lines 565–603) currently requires `compiled_id == board_env_name` (enforced by `test_repo_platformio_board_ids_match_env_names`). Because the locked PR-361 Charter mandates keeping `-DBOARD_ID=\"esp32dev\"` in `[env:esp32dev_ota]` (so existing manifest asset lookup matches `"esp32dev"`), `deploy_release.py --boards esp32dev_ota` will abort unless a future change adds an explicit env-to-board-id mapping or distinct `BOARD_ID`. `scripts/deploy_release.py` and `DEFAULT_BOARDS` are intentionally left unchanged in this PR, and this caveat is documented truthfully in `docs/developer/ota-update-system.md` and flagged for the Chief Architect / maintainer.

### Non-Goal Confirmation
- `hardware/esp32dev/partitions.csv` is NOT modified.
- `cblabs-org/esp32-app-foundation-releases` is NOT modified.
- `OTAUpdateManager` default channel remains `"stable"`.

## 4. Outcome & Session Log

- `2026-12-20`: Claimed `PR-361` on branch `feat/pr-361-esp32dev-size-gate-and-ota-profile` (stacked on `feat/pr-364-esp32dev-config-and-wifi-test` @ `482eb7c7`).
- `2026-12-20`: Authored 3 sequential Work Orders (`WO-361.1`, `WO-361.2`, `WO-361.3`). Pre-approval `pa-critic` returned `PASS_WITH_NOTES` and caught stale `DEFAULT_NONE=y` cert-bundle wording vs `sdkconfig.defaults:232-235` (`DEFAULT_CMN=y` is the real default; `DEFAULT_NONE=y` triggers an ESP-IDF CMake `.S` bug) plus exact log string `Channel '%s' not found in manifest (channels=%d) — no update for this channel`, CI `rc` accumulation, and `math.isfinite()` / inline `#` comment stripping. All findings fixed before locking `spec_hash` via `pa pr approve-plan PR-361`.
- `2026-12-20`: **`WO-361.1` COMPLETED** (`2069c192`, report `eb40b86f`): added stdlib-only `scripts/check_firmware_size.py` + 50 unit tests in `scripts/tests/test_check_firmware_size.py` (50/50 passed in 0.07s).
- `2026-12-20`: **`WO-361.2` COMPLETED** (`52400050`, report `4ac92995`): added `[env:esp32dev_ota]` (inheriting `-DBOARD_ID="esp32dev"`) to `platformio.ini`, wired `esp32dev_ota` into `.github/workflows/ci.yml` `root-esp32` matrix, and added `Check firmware app-slot size` step (`--warn-pct 85 --fail-pct 98 --github-annotations` with `rc` accumulation). `117 passed in 1.57s`, YAML OK.
- `2026-12-20`: **PA Build Gate (`pio_build("esp32dev_ota")`, compile-only):** succeeded in `1m49s` — `RAM: 66,248 bytes`, `Flash: 1,455,795 bytes`, `firmware.bin: 1,456,192 bytes` / `1,572,864 bytes` (`92.6% used, 113.9 KB free`). `scripts/check_firmware_size.py` exited `0` with `[WARNING]`.
- `2026-12-20`: **`WO-361.3` COMPLETED** (`a62e05dd`, report `b32bf6a7`): updated `docs/developer/performance-guide.md` (fixed stale `DEFAULT_NONE` wording, updated partition table, added lean `esp32dev` profile with measured numbers), `docs/developer/build-system.md` (added `esp32dev_ota` env & size gate section, fixed stale `partitions.esp32dev.csv`), and `docs/developer/ota-update-system.md` (`#365` release-channel gap callout, `[env:esp32dev_ota]` snippet, `deploy_release.py` `validate_board_ids()` compatibility caveat, CI size gate note).
- **Receipt note:** `pa wo verify` exited `1` on all 3 WOs solely due to pre-existing untracked sibling PA directories (`pr-362-*`, `pr-363-*`, `programme-esp32dev-hardening/`) and `PROJECT.md`/`WORKORDER.md` untracked files; `receipt_id: null` recorded honestly per handoff instructions.
- **Maintainer follow-up note (`deploy_release.py`):** `validate_board_ids()` (`scripts/deploy_release.py:565-603`, tested by `test_repo_platformio_board_ids_match_env_names`) enforces `compiled_id == board_env_name`. Because the locked Charter mandates keeping `-DBOARD_ID="esp32dev"` in `[env:esp32dev_ota]`, `deploy_release.py --boards esp32dev_ota` will abort until either an env-to-board-id mapping is added or a distinct `BOARD_ID` is chosen. `scripts/deploy_release.py` and `DEFAULT_BOARDS` were left unchanged.
