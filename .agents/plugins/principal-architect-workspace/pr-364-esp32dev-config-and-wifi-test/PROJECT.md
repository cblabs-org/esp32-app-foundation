---
schema_version: 1
charter:
  pr_id: PR-364
  programme_id: prog-esp32dev-hardening
  slug: pr-364-esp32dev-config-and-wifi-test
  title: 'fix(esp32dev,test): rewrite stale test_wifi for ConfigManager and enable
    Boya flash support (Resolves #364, #367)'
  branch: feat/pr-364-esp32dev-config-and-wifi-test
  base_branch: main
  depends_on: []
  allowed_modules:
  - test/test_hardware/test_wifi/
  - test/test_unit/test_wifiManager/
  - hardware/esp32dev/sdkconfig.defaults
  - platformio.ini
  required_skills:
  - embedded-systems
  - framework-expert
  - pio-antigravity
  verification_floor:
  - python3 scripts/check_newlib_printf.py && pytest scripts/tests/ && python3 scripts/doc_lint.py
    && python3 scripts/check_doc_cpp_samples.py
  charter_locked: true
  charter_hash: d3c85d0e4e394d6d2b029c274106cd7fedc548a6a5b5a8e9a37dc7a5b7e1e711
status: PLANNED
approved_at: null
github_pr: null
work_orders: []
---

# PR-364 — fix(esp32dev,test): rewrite stale test_wifi for ConfigManager and enable Boya flash support (Resolves #364, #367)

## 1. PR Charter: Scope, Goals, & Non-Goals

**Issues Resolved:** `#364` (`test_hardware/test_wifi` calls removed `WifiManager::loadConfig()`), `#367` (enable `SPI_FLASH_SUPPORT_BOYA_CHIP` for `esp32dev` clones).

### Goals
1. **Fix `test/test_hardware/test_wifi/test_main.cpp` (`#364` Option A):**
   - Rewrite save/load/reset tests against the current `IConfigurable` / `ConfigManager` persistence API (`updateWiFi()` → `ConfigManager` save → fresh `WifiManager` `applyConfig()`, and `resetConfig()` clearing persisted credentials).
   - Verify compilation with `pio_test` (`environment: "esp32dev"`, `filter: "test_hardware/test_wifi"`, `withoutUploading: true`).
2. **Enable Boya flash support cleanly (`#367` Option A):**
   - Create `hardware/esp32dev/sdkconfig.defaults` containing `CONFIG_SPI_FLASH_SUPPORT_BOYA_CHIP=y` (follows `pr-19-sdkconfig-layering`, keeping S3/crowpanel configs unchanged).
   - Chain it in `[env:esp32dev]` in `platformio.ini` (`-DSDKCONFIG_DEFAULTS="sdkconfig.defaults;hardware/esp32dev/sdkconfig.defaults"`). Note `esp32dev_ha` inherits `[env:esp32dev]`.
   - Measure and report the `esp32dev` flash/IRAM delta (keeping `#361`'s 92.6% slot headroom in mind).

### Non-Goals
- Do NOT edit root `sdkconfig.defaults` (`#367` Option B rejected).
- Do NOT touch CI workflows (compile-only `test_hardware/*` in CI can be a separate follow-up issue if desired).
- Do NOT change `hardware/esp32dev/partitions.csv` (`#361` T4).

## 2. Architectural Requirements, Cross-PR Interfaces, & Required Skills/Tools

- **SDKConfig layering:** Regenerate/verify `esp32dev` config via `pio_build` (note Kconfig caches values in `sdkconfig.esp32dev`).
- **Required skills for WOs:** `embedded-systems`, `framework-expert`, `pio-antigravity`.

## 3. Implementation Plan & Work Order Breakdown

## 4. Outcome & Session Log
