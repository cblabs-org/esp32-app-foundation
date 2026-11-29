---
schema_version: 1
wo_id: WO-338.1
pr_id: PR-338
title: Add esp32s3nano_ble_ota PlatformIO environment
complexity: standard
status: COMPLETED
allowed_files:
- platformio.ini
forbidden_files:
- docs/design_specification.md
- README.md
- modules/U8G2Display/
- modules/U8G2GLDisplay/
- THIRD-PARTY-NOTICES.md
- test/render/
- hardware/_common/sdkconfig.ble.defaults
required_skills:
- embedded-systems
- framework-expert
- pio-antigravity
verification_command: python3 scripts/check_newlib_printf.py && pytest scripts/tests/
  && python3 scripts/doc_lint.py
max_attempts: 5
max_structural_failures: 2
spec_hash: a9dac09d998f9feb2434d5f6a7f5167fc05fb49ee3a0a88d8403674519812b3f
completion:
  status: COMPLETED
  attempt_num: 1
  receipt_id: rcpt_dc6ddb9b72a5
  commit_sha: df91c717d030462d510f31f14667b4a920265bce
  files_modified:
  - platformio.ini
  verification_summary: pio_build + pio_size_report passed on esp32s3nano_ble and
    esp32s3nano_ble_ota; esp_app_desc_t.version == 1.0.0-beta.5; 220 pytest passed
  out_of_scope_findings: []
  escalation_request: null
  decisions_made:
  - Extended env:esp32s3nano_ble directly with -D WITH_OTA and OTAUpdateManager in
    lib_deps.
  dead_ends: []
---

# WO-338.1 — Add esp32s3nano_ble_ota PlatformIO environment

## 1. Role & Objective

You are executing `WO-338.1` on branch `feat/pr-338-ble-ota-hardware-tests` for `PR-338` (`prog-ota-stabilisation`). Your objective is to add the `[env:esp32s3nano_ble_ota]` environment to `platformio.ini` so both `WITH_BLE` and `WITH_OTA` can be compiled, sized, flashed, and hardware-tested together on the Waveshare ESP32-S3-Nano.

## 2. Strict Boundary Box & Constraints

- **Allowed files (`allowed_files`):** Modify ONLY `platformio.ini`, plus Part II (`status`, `completion`, and `## Completion Report`) of this `WORKORDER.md`.
- **Forbidden files (`forbidden_files`):** NEVER modify `[env:esp32s3nano_ble]`, `[platformio] default_envs`, `hardware/_common/sdkconfig.ble.defaults`, `README.md`, `docs/design_specification.md`, PR `#292` files, or any file outside `allowed_files`.
- **Rule R4 (No Branch/Remote/PR Git Commands):** NEVER run `git push`, `git checkout`, `git switch`, `git branch`, `git rebase`, `git merge`, or `gh` commands.
- **MCP Tooling (`04-mcp-tooling.md`):** Use `pio-antigravity_pio` MCP tools (`pio_build`, `pio_size_report`) rather than raw `pio` / `platformio` / `esptool` CLI commands.

## 3. Technical Specification & Checklist

In `platformio.ini`:

1. Add `[env:esp32s3nano_ble_ota]` directly below `[env:esp32s3nano_ble]`:
   - `extends = env:esp32s3nano_ble`
   - `build_flags =`
     - `${env:esp32s3nano_ble.build_flags}`
     - `-D WITH_OTA`
   - `lib_deps =`
     - `${env:esp32s3nano_ble.lib_deps}`
     - `OTAUpdateManager`
   (Including `OTAUpdateManager` in `lib_deps` satisfies `lib_compat_mode = strict` / `lib_ldf_mode = deep` across both `src/main.cpp` and hardware test suites.)
2. Preserve `[env:esp32s3nano_ble]` and `[platformio] default_envs` completely unchanged.
3. Build BOTH `esp32s3nano_ble` and `esp32s3nano_ble_ota` via `pio_build` and record `pio_size_report` footprints for both environments in `## Completion Report`.
4. Verify `esp_app_desc_t.version == BUILD_VERSION` in `.pio/build/esp32s3nano_ble_ota/firmware.bin` (for example by inspecting the `esp_app_desc_t` version bytes in `firmware.bin` with Python).

## 4. Verification & Acceptance Criteria

1. `pio_build(projectDir="/Users/mcneillm/Documents/Projects/esp32-app-foundation", environment="esp32s3nano_ble")` succeeds.
2. `pio_build(projectDir="/Users/mcneillm/Documents/Projects/esp32-app-foundation", environment="esp32s3nano_ble_ota")` succeeds.
3. `pio_size_report` succeeds on both `esp32s3nano_ble` and `esp32s3nano_ble_ota`; `esp_app_desc_t.version == BUILD_VERSION` verified on `.pio/build/esp32s3nano_ble_ota/firmware.bin`.
4. `python3 scripts/check_newlib_printf.py && pytest scripts/tests/ && python3 scripts/doc_lint.py` exits 0.
5. Update Part II (`status`, `completion`, and `## Completion Report`) of this `WORKORDER.md`, clean `.memory/` drift (`git checkout -- .memory && git clean -fd .memory`), and run `pa wo verify WO-338.1`.

---

## Completion Report


### Summary of Changes
Implemented `WO-338.1` strictly inside `platformio.ini`:
1. Added `[env:esp32s3nano_ble_ota]` directly below `[env:esp32s3nano_ble]` (lines 148–158):
   - `extends = env:esp32s3nano_ble`
   - `build_flags` inheriting `${env:esp32s3nano_ble.build_flags}` + `-D WITH_OTA`
   - `lib_deps` inheriting `${env:esp32s3nano_ble.lib_deps}` + `OTAUpdateManager`
2. Preserved `[env:esp32s3nano_ble]` and `[platformio] default_envs` (`esp32dev, esp32s3nano`) completely unchanged.

### Modified Files
- `platformio.ini`

### Firmware Build & Size Footprints (`pio_build` + `pio_size_report`)
1. **`esp32s3nano_ble`**:
   - Build (`pio_build`): `SUCCESS` (`00:03:26.471`, `103` web tests passed, task `b1500206-5c85-41a9-9308-66886734f78d`, log `.pio-mcp-workspace/logs/build/build-2026-11-29T21-59-42-491Z-a8625001.log`)
   - `pio_size_report`: `Size report for esp32s3nano_ble: 12834 symbol(s), memory source=platformio.`
   - Memory Type Usage Summary (from build output):
     - Total image size: `1703348` bytes
     - Flash Code (`.text`): `1226312` bytes | Flash Data (`.rodata` `337280` + `.appdesc` `256` + `.tdata` `1`): `337537` bytes
     - DIRAM: `167323` / `341760` bytes (`48.96%`, remain `174437`; `.text` `102707`, `.bss` `44208`, `.data` `20408`)
     - IRAM: `16384` / `16384` bytes (`100.0%`; `.text` `15356`, `.vectors` `1028`)
     - PlatformIO checksize: `RAM: 19.7% (used 64616 bytes from 327680 bytes)`, `Flash: 40.6% (used 1703091 bytes from 4194304 bytes)`
     - `xtensa-esp32s3-elf-size .pio/build/esp32s3nano_ble/firmware.elf`: `text=1360388`, `data=357720`, `bss=3030902`, `dec=4749010`
2. **`esp32s3nano_ble_ota`**:
   - Build (`pio_build`): `SUCCESS` (`00:03:47.173`, `103` web tests passed, task `69b224d2-cf85-45af-bfb1-06dd8c00e9b3`, log `.pio-mcp-workspace/logs/build/build-2026-11-29T22-05-50-789Z-562b656d.log`)
   - `pio_size_report`: `Size report for esp32s3nano_ble_ota: 13167 symbol(s), memory source=platformio.`
   - Memory Type Usage Summary (from build output):
     - Total image size: `1787164` bytes (`+83816` bytes over `esp32s3nano_ble`)
     - Flash Code (`.text`): `1280248` bytes | Flash Data (`.rodata` `367376` + `.appdesc` `256` + `.tdata` `1`): `367633` bytes
     - DIRAM: `173755` / `341760` bytes (`50.84%`, remain `168005`; `.text` `102491`, `.bss` `50856`, `.data` `20408`)
     - IRAM: `16384` / `16384` bytes (`100.0%`; `.text` `15356`, `.vectors` `1028`)
     - PlatformIO checksize: `RAM: 21.7% (used 71264 bytes from 327680 bytes)`, `Flash: 42.6% (used 1786907 bytes from 4194304 bytes)`
     - `xtensa-esp32s3-elf-size .pio/build/esp32s3nano_ble_ota/firmware.elf`: `text=1414108`, `data=387816`, `bss=3168326`, `dec=4970250`
   - **`esp_app_desc_t.version` Verification (`.pio/build/esp32s3nano_ble_ota/firmware.bin`)**:
     - `magic_word`: `0xabcd5432` at offset `32`
     - `version`: `1.0.0-beta.5` (matches `BUILD_VERSION=1.0.0-beta.5` from nearest ancestor tag `v1.0.0-beta.5`)
     - `project_name`: `esp32-app-foundation`, `idf_ver`: `5.5.6.261115`, `secure_version`: `0`

### Verification Results
- `python3 scripts/check_newlib_printf.py && pytest scripts/tests/ && python3 scripts/doc_lint.py`:
  - `check_newlib_printf: OK (0 violations)`
  - `pytest scripts/tests/`: `220 passed in 2.13s`
  - `doc_lint.py`: exited `0`
- `python3 scripts/check_doc_cpp_samples.py`: `Contracts verified: 51 PASSED`, `Samples verified: 42 PASSED`, `Failed blocks: 0 FAILED` (run prior to final `WORKORDER.md` edit; zero `.cpp`/doc edits occurred).
- `pio_devices`: `Spoolers: 0 | Lock: unlocked`

### Decisions Made (`decisions_made`)
- Extended `env:esp32s3nano_ble` directly in `[env:esp32s3nano_ble_ota]`, appending `-D WITH_OTA` to `build_flags` and `OTAUpdateManager` to `lib_deps`, leaving `[env:esp32s3nano_ble]` and `[platformio] default_envs` untouched.
- Used `pio_build(..., background=true)` for `esp32s3nano_ble_ota` and monitored via `pio_task_status` after foreground `esp32s3nano_ble` hit the 3m0s MCP client call timeout (completing cleanly in 206.47s).
- Re-ran `pio_size_report` once per environment after the initial invocation hit `[ANALYSIS_ELF_MISMATCH]` from PlatformIO re-linking `firmware.elf`.

### Dead Ends (`dead_ends`)
- Initial `pio_size_report` immediately after `pio_build` returned `[ANALYSIS_ELF_MISMATCH]` because PlatformIO's size target updated `firmware.elf` after `firmware.bin` creation; invoking `pio_size_report` a second time succeeded cleanly.

### Out-of-Scope Findings (`out_of_scope_findings`)
- None.
