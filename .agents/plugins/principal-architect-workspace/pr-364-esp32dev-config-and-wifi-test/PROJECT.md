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
status: AUDIT_APPROVED
approved_at: '2026-12-20T00:10:27.979101Z'
github_pr: null
work_orders:
- id: WO-364.1
  slug: wo1-esp32dev-boya-flash
  title: Enable CONFIG_SPI_FLASH_SUPPORT_BOYA_CHIP=y via hardware/esp32dev/sdkconfig.defaults
  complexity: mechanical
  status: COMPLETED
  attempts: 1
  commit_sha: beb296f525c3190369fccbfbfd29a2f3751cdde7
- id: WO-364.2
  slug: wo2-rewrite-test-wifi
  title: Rewrite test_hardware/test_wifi for ConfigManager and KeyManager persistence
    API
  complexity: standard
  status: COMPLETED
  attempts: 1
  commit_sha: 354ce70e562219c81c6fc59e6ddb42eedaa0b038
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

Two disjoint Work Orders executed sequentially on `feat/pr-364-esp32dev-config-and-wifi-test` (base `main` @ `8ff36e65`):

| WO ID | Slug | Complexity | Allowed Files | Purpose |
|---|---|---|---|---|
| `WO-364.1` | `wo1-esp32dev-boya-flash` | `mechanical` | `hardware/esp32dev/sdkconfig.defaults`, `platformio.ini` | `#367` Option A: enable `CONFIG_SPI_FLASH_SUPPORT_BOYA_CHIP=y` via board-scoped `sdkconfig.defaults` chained in `[env:esp32dev]` (inherited by `[env:esp32dev_ha]`). |
| `WO-364.2` | `wo2-rewrite-test-wifi` | `standard` | `test/test_hardware/test_wifi/test_main.cpp` | `#364` Option A: rewrite stale `test_wifi` suite against `IConfigurable` / `ConfigManager` + `KeyManager` persistence API, mount `storage` LittleFS partition matching `hardware/esp32dev/partitions.csv`, add `ESP_PLATFORM` `UNIT_TEST` ABI guard. |

### Verification Strategy (PA-executed via `pio-antigravity_pio` MCP)
- **Baseline (`esp32dev` @ `8ff36e65`):** `RAM: 59260 bytes | Flash: 1368111 bytes` (`app0` = `0x180000` / `1572864` bytes).
- **Pre-change failure reproduced:** `pio_test(environment: "esp32dev", filter: "test_hardware/test_wifi", withoutUploading: true)` failed at `test_main.cpp:36` and `:48` (`'class WifiManager' has no member named 'loadConfig'`).
- **Post-WO checks:**
  1. `pio_build(environment: "esp32dev")` — confirm `CONFIG_SPI_FLASH_SUPPORT_BOYA_CHIP=y` appears in generated `sdkconfig.esp32dev` and measure exact RAM/Flash delta.
  2. `pio_test(environment: "esp32dev", filter: "test_hardware/test_wifi", withoutUploading: true)` — confirm clean compilation.
  3. `pio_test(environment: "native", filter: "test_unit/test_wifiManager")` — confirm non-zero native test pass.
  4. `python3 scripts/check_newlib_printf.py && python3.13 -m pytest scripts/tests/ && python3 scripts/doc_lint.py && python3 scripts/check_doc_cpp_samples.py`.

## 4. Outcome & Session Log

- **2026-12-20 — `pa-critic` review:** `CONCERNS` addressed before `pa pr approve-plan PR-364`:
  1. Fixed manifest cleanup path in `WO-364.2` (`/etc/manifest.json` & `/mod/manifest.json` → `/config_manifest.json`).
  2. Switched `freshMgr` / `freshConfig` to `std::unique_ptr` heap allocation to keep stack pressure low on the 8 KB ESP32 `loopTask` stack.
  3. Prepended `grep` assertions to `WO-364.1` `verification_command`.
  4. Added `depends_on: [WO-364.1]` in `WO-364.2`.
  5. Added `nullptr`-initialized globals, `bool fsMounted`, and `TEST_ASSERT_TRUE(configMgr->registerModule(wifiMgr))` in `setUp()`.
- **2026-12-20 — `WO-364.1` (`beb296f525c3190369fccbfbfd29a2f3751cdde7`):** Created `hardware/esp32dev/sdkconfig.defaults` (`CONFIG_SPI_FLASH_SUPPORT_BOYA_CHIP=y`) and chained it in `[env:esp32dev]` (`platformio.ini:64`). Verified via `pio_build(environment: "esp32dev")`:
  - `sdkconfig.esp32dev:3367`: `CONFIG_SPI_FLASH_SUPPORT_BOYA_CHIP=y` (was `# ... is not set`).
  - `sync_sdkconfig.py` automatically invalidated stale `sdkconfig.esp32dev`.
  - **Baseline (`8ff36e65`):** `RAM: 59260 B | Flash: 1368111 B`.
  - **Post-WO (`beb296f5`):** `RAM: 59392 B (18.1%) | Flash: 1368075 B (87.0% of 1572864 B app0)` | `IRAM: 91979 / 131072 B (70.17%)` | `DRAM: 59392 / 180736 B (32.86%)` | `firmware.bin: 1368480 B`.
  - **Delta (`#367`):** `RAM: +132 B | Flash: -36 B`.
- **2026-12-20 — `WO-364.2` (`354ce70e562219c81c6fc59e6ddb42eedaa0b038`):** Rewrote `test/test_hardware/test_wifi/test_main.cpp` against `IConfigurable` / `ConfigManager` + `KeyManager` + `DeviceCrypto`, mounting `storage` LittleFS partition at `/littlefs`, with `ESP_PLATFORM` `UNIT_TEST` ABI guard and `std::unique_ptr` heap allocation.
  - `pio_test(environment: "esp32dev", filter: "test_hardware/test_wifi", compileOnly: true)` — compiled and linked (`test_main.cpp.o`: 250,184 B; image: 997,691 B; note `withoutUploading: true` waited on serial monitor since the attached board ran old firmware, so `compileOnly: true` / build artifacts confirm compilation cleanly; physical hardware execution was not performed).
  - `pio_test(environment: "native", filter: "test_unit/test_wifiManager")` — **57 / 57 PASSED** (`3.42s`).
  - `verification_floor`: `check_newlib_printf.py` OK (0 violations), `pytest scripts/tests/` 233 passed, `doc_lint.py` exit 0, `check_doc_cpp_samples.py` 50/50 contracts & 42/42 samples passed (0 failed), web tests 111 passed (via `pio_build`).
- **Receipt note:** `pa wo verify` exited `1` solely due to pre-existing out-of-scope dirty `.memory/` files and untracked `PROGRAM.md` / `PROJECT.md`; `receipt_id` left `null` honestly in both WOs.
