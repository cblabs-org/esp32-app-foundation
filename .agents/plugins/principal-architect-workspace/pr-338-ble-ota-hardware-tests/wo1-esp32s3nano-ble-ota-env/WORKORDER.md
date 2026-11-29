---
schema_version: 1
wo_id: WO-338.1
pr_id: PR-338
title: Add esp32s3nano_ble_ota PlatformIO environment
complexity: standard
status: PENDING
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
completion: null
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
