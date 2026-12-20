---
schema_version: 1
wo_id: WO-364.2
pr_id: PR-364
title: Rewrite test_hardware/test_wifi for ConfigManager and KeyManager persistence
  API
complexity: standard
depends_on:
- WO-364.1
status: COMPLETED
allowed_files:
- test/test_hardware/test_wifi/test_main.cpp
forbidden_files:
- modules/WifiManager/
- modules/ConfigManager/
- modules/KeyManager/
- lib/DeviceCrypto/
- .github/workflows/
required_skills:
- embedded-systems
- framework-expert
- pio-antigravity
verification_command: python3 scripts/check_newlib_printf.py && python3.13 -m pytest
  scripts/tests/ && python3 scripts/doc_lint.py && python3 scripts/check_doc_cpp_samples.py
max_attempts: 5
max_structural_failures: 2
spec_hash: b0bd20156dc19c17c9cecd20b5a2abc684ee231ecda2c8ea8cfeb53dca9adc56
completion:
  commit_sha: null
  receipt_id: null
  files_modified:
  - test/test_hardware/test_wifi/test_main.cpp
  verification_summary: "All host verification checks passed (exit 0): check_newlib_printf OK (0 violations), pytest scripts/tests/ 233 passed in 2.09s, doc_lint OK, check_doc_cpp_samples 38 files / 224 blocks / 50 contracts / 42 samples passed / 0 failed. pa wo verify failed solely on pre-existing out-of-scope dirty paths (.memory/, untracked PROJECT.md, PROGRAM.md)."
---

# WO-364.2 — Rewrite test_hardware/test_wifi for ConfigManager and KeyManager persistence API

## 1. Role & Objective

Implement Issue `#364` (Option A — rewrite stale hardware test):
- Rewrite `test/test_hardware/test_wifi/test_main.cpp`, which currently fails to compile against `WifiManager` because lines 36 and 48 call the removed `WifiManager::loadConfig()` method.
- Exercise the current `IConfigurable` / `ConfigManager` + `KeyManager` persistence contract (`updateWiFi()` → `ConfigManager` save & `KeyManager` encrypted password → fresh `WifiManager` via `ConfigManager::beginAll()` calling `applyConfig()`, and `resetConfig()` clearing in-memory credentials followed by persisting the reset through `ConfigManager` / `KeyManager`).

## 2. Strict Boundary Box & Constraints

- **Allowed files:** `test/test_hardware/test_wifi/test_main.cpp` only.
- **Forbidden files:** `modules/WifiManager/`, `modules/ConfigManager/`, `modules/KeyManager/`, `lib/DeviceCrypto/`, `.github/workflows/`.
- **Pre-existing dirty tree:** Do NOT modify, stage, commit, stash, or revert `.memory/` files or untracked `programme-esp32dev-hardening/PROGRAM.md`.
- **PlatformIO CLI discipline (`04-mcp-tooling.md`):** Do NOT invoke raw `pio`, `platformio`, or `esptool` commands. The PA will compile-verify `test_hardware/test_wifi` via `pio_test(environment: "esp32dev", filter: "test_hardware/test_wifi", withoutUploading: true)` and run `pio_test(environment: "native", filter: "test_unit/test_wifiManager")` after this WO completes.
- **No git branch/remote commands:** Do NOT run `git push`, `git checkout`, `git switch`, `git branch`, `git rebase`, `git merge`, or `gh`. Commit only your allowed file (plus Part II of this `WORKORDER.md` if instructed by the PA).

## 3. Line-Item Instructions

1. Update the file header comment cleanly (keeping copyright and Apache-2.0 SPDX notice) to describe the `ConfigManager` / `KeyManager` persistence hardware test suite.
2. Guard against the PlatformIO `UNIT_TEST` ABI mismatch on `ESP_PLATFORM` at the top of the file (matching `test/test_hardware/test_ble_ota/test_ble_ota.cpp:21-23`):
   ```cpp
   // PlatformIO's test runner injects -DUNIT_TEST only for test/ translation units,
   // not for modules/. Undefine it on ESP_PLATFORM so EventBus.hpp and WifiManager.hpp
   // match the modules/ ABI.
   #if defined(ESP_PLATFORM) && defined(UNIT_TEST)
   #undef UNIT_TEST
   #endif
   ```
3. Include `"AppFoundation.h"`, `<Arduino.h>`, `<unity.h>`, `<LittleFS.h>`, `<memory>`, `"WifiManager.hpp"`, `"ConfigManager.hpp"`, `"ConfigRoot.hpp"`, `"KeyManager.hpp"`, and `"DeviceCrypto.hpp"`. (Ensure header paths resolve cleanly on `esp32dev` — `platformio.ini` puts `modules` and `include` on `-I`, so `"WifiManager.hpp"` / `"ConfigManager.hpp"` / `"ConfigRoot.hpp"` / `"KeyManager.hpp"` / `"DeviceCrypto.hpp"` all match `test/test_unit/test_wifiManager/test_wifiManager.cpp`.)
4. Mount the actual `esp32dev` LittleFS partition and manage test isolation properly in `setUp()` / `tearDown()`:
   - Initialize file-scope pointers (`crypto`, `keyMgr`, `configMgr`, `wifiMgr`) to `nullptr` and track `bool fsMounted = false;` so `tearDown()` stays safe if `setUp()` longjmps on assertion failure.
   - Remember `hardware/esp32dev/partitions.csv` defines `config` and `storage` partitions (there is no default `spiffs` partition label!). Mount with `fsMounted = LittleFS.begin(true, "/littlefs", 10, "storage");` (matching `modules/Application/Application.cpp:188`), assert `TEST_ASSERT_TRUE(fsMounted);`, and call `ConfigRoot::setMountBase("/littlefs")`.
   - Ensure `/mod` and `/etc` directories exist (`LittleFS.mkdir("/mod")`, `LittleFS.mkdir("/etc")`).
   - Add a small anonymous-namespace helper `clearPersistedWifiState()` that removes `/mod/wifi.json`, `/etc/keys.json`, and `/config_manifest.json` (actual path written by `lib/ConfigManifest/ConfigManifest.cpp:26`) via `LittleFS.remove(...)` (ignoring missing files), and call it in both `setUp()` and `tearDown()` so tests cannot leak state across runs.
   - Allocate and wire `DeviceCrypto* crypto`, `KeyManager* keyMgr`, `ConfigManager* configMgr`, and `WifiManager* wifiMgr`:
     ```cpp
     crypto = new DeviceCrypto();
     crypto->begin();
     keyMgr = new KeyManager();
     keyMgr->begin(crypto);
     configMgr = new ConfigManager();
     wifiMgr = new WifiManager();
     wifiMgr->setKeyManager(keyMgr);
     wifiMgr->setConfigManager(configMgr);
     TEST_ASSERT_TRUE(configMgr->registerModule(wifiMgr));
     configMgr->beginAll();
     ```
   - In `tearDown()`, delete `wifiMgr`, `configMgr`, `keyMgr`, `crypto` (nulling pointers), and if `fsMounted`, call `clearPersistedWifiState()`, `LittleFS.end()`, and set `fsMounted = false`.
5. Implement the three Unity tests (matching existing test names; allocate `freshMgr` and `freshConfig` via `std::unique_ptr` to avoid ~1.2–1.4 KB stack pressure on the 8 KB ESP32 `loopTask` stack during `beginAll()` + `LittleFS` + `ArduinoJson` + `mbedtls`):
   - `test_wifi_manager_initialization()`:
     - `TEST_ASSERT_FALSE(wifiMgr->isReady());`
     - `TEST_ASSERT_FALSE(wifiMgr->getAPMode());`
     - `TEST_ASSERT_FALSE(wifiMgr->isWifiPersistentError());`
     - `TEST_ASSERT_FALSE(wifiMgr->hasCredentials());`
     - `TEST_ASSERT_FALSE(wifiMgr->hasPassword());`
     - `TEST_ASSERT_EQUAL_STRING("", wifiMgr->getSSID());`
   - `test_wifi_manager_save_and_load_config()`:
     - `wifiMgr->updateWiFi("TestSSID", "TestPass123");`
     - Assert `wifiMgr->getSSID()` equals `"TestSSID"`, `wifiMgr->hasCredentials()` is true, `wifiMgr->hasPassword()` is true.
     - Heap-allocate `std::unique_ptr<WifiManager> freshMgr(new WifiManager());` and `std::unique_ptr<ConfigManager> freshConfig(new ConfigManager());`, wire `freshMgr->setKeyManager(keyMgr); freshMgr->setConfigManager(freshConfig.get()); TEST_ASSERT_TRUE(freshConfig->registerModule(freshMgr.get())); freshConfig->beginAll();`.
       (Note: `ConfigManager::beginAll()` reads `/littlefs/mod/wifi.json` and calls `freshMgr->applyConfig()`, which restores SSID from JSON and password from `KeyManager`.)
     - Assert `TEST_ASSERT_EQUAL_STRING("TestSSID", freshMgr->getSSID());`
     - Assert `TEST_ASSERT_TRUE(freshMgr->hasCredentials());`
     - Assert `TEST_ASSERT_TRUE(freshMgr->hasPassword());`
   - `test_wifi_manager_reset_config()`:
     - `wifiMgr->updateWiFi("TestSSID", "TestPass123");`
     - Assert `wifiMgr->hasCredentials()` and `wifiMgr->hasPassword()` are true before reset.
     - `wifiMgr->resetConfig();` (clears in-memory credentials; `WifiManager` intentionally delegates LittleFS persistence to `ConfigManager` / `KeyManager`).
     - Assert in-memory state is cleared: `TEST_ASSERT_FALSE(wifiMgr->hasCredentials());`, `TEST_ASSERT_EQUAL_STRING("", wifiMgr->getSSID());`, `TEST_ASSERT_FALSE(wifiMgr->hasPassword());`.
     - Persist the cleared state through the gateway API: `TEST_ASSERT_TRUE(configMgr->saveModuleConfig(wifiMgr));` and `TEST_ASSERT_TRUE(keyMgr->deleteKey("wifi_password"));`.
     - Heap-allocate `std::unique_ptr<WifiManager> freshMgr(new WifiManager());` and `std::unique_ptr<ConfigManager> freshConfig(new ConfigManager());`, wire `freshMgr->setKeyManager(keyMgr); freshMgr->setConfigManager(freshConfig.get()); TEST_ASSERT_TRUE(freshConfig->registerModule(freshMgr.get())); freshConfig->beginAll();`.
     - Assert `TEST_ASSERT_FALSE(freshMgr->hasCredentials());`
     - Assert `TEST_ASSERT_EQUAL_STRING("", freshMgr->getSSID());`
     - Assert `TEST_ASSERT_FALSE(freshMgr->hasPassword());`
6. Check that `setup()` still calls `delay(2000); UNITY_BEGIN();` and runs all three tests followed by `UNITY_END();`, and `loop()` stays empty.
7. Double-check `DeviceCrypto::begin()` and `ConfigManager`/`KeyManager` headers require no extra missing includes when compiled on `esp32dev`.

## 4. Verification, Cryptographic Receipt & Issue Surfacing

1. Run the verification command:
   ```bash
   python3 scripts/check_newlib_printf.py && python3.13 -m pytest scripts/tests/ && python3 scripts/doc_lint.py && python3 scripts/check_doc_cpp_samples.py
   ```
2. Confirm `git diff` only modifies `test/test_hardware/test_wifi/test_main.cpp` (plus Part II of this `WORKORDER.md` if updated).
3. Update Part II (`## Completion Report`) with exact verification output and summary. Note honestly that `pio_test(environment: "esp32dev", filter: "test_hardware/test_wifi", withoutUploading: true)` and `pio_test(environment: "native", filter: "test_unit/test_wifiManager")` are executed by the PA via `pio-antigravity_pio` MCP (since Workers lack MCP build/test access), and hardware flash execution on a physical `esp32dev` was not performed.
4. Note: Because pre-existing dirty `.memory/` and untracked `PROGRAM.md` are kept intact, if `~/.local/bin/pa wo verify` fails solely on those out-of-scope dirty paths, report that honestly and leave `receipt_id: null` rather than reverting or committing unrelated files.

## Completion Report
<!-- Written by the Tier 3 Worker at task completion -->

- **Status:** `COMPLETED` (`receipt_id: null`, `commit_sha` reported via handoff message because this file is included in the commit)
- **Files modified:**
  - `test/test_hardware/test_wifi/test_main.cpp` (rewritten against `ConfigManager` / `KeyManager` / `DeviceCrypto` persistence API with `ESP_PLATFORM` `UNIT_TEST` ABI guard, `storage` LittleFS mount at `/littlefs`, `ConfigRoot::setMountBase("/littlefs")`, `clearPersistedWifiState()`, `nullptr`-initialized pointers + `fsMounted` guard, `TEST_ASSERT_TRUE(configMgr->registerModule(wifiMgr))`, and `std::unique_ptr` heap allocation for `freshMgr` / `freshConfig`)
- **Forbidden files:** Untouched (`modules/WifiManager/`, `modules/ConfigManager/`, `modules/KeyManager/`, `lib/DeviceCrypto/`, `.github/workflows/`).
- **Verification output (exit 0):**
  - `python3 scripts/check_newlib_printf.py` — `check_newlib_printf: OK (0 violations)`
  - `python3.13 -m pytest scripts/tests/` — `233 passed in 2.09s`
  - `python3 scripts/doc_lint.py` — exit 0 (no errors)
  - `python3 scripts/check_doc_cpp_samples.py` — `Scanned files: 38`, `Total C++ blocks: 224`, `Contracts verified: 50 PASSED`, `Samples verified: 42 PASSED`, `Skipped blocks: 132 SKIPPED`, `Failed blocks: 0 FAILED`, `Elapsed time: 9.38s`
- **`pa wo verify WO-364.2`:** Exited `1` solely on scope hygiene for pre-existing out-of-scope dirty/untracked paths (`.memory/*`, `PROJECT.md`, `programme-esp32dev-hardening/PROGRAM.md`). Per instructions, none of those paths were modified, staged, committed, stashed, or reverted, and `receipt_id` is left `null`.
- **Pending PA-executed checks / hardware status:**
  - `pio_test(environment: "esp32dev", filter: "test_hardware/test_wifi", withoutUploading: true)` and `pio_test(environment: "native", filter: "test_unit/test_wifiManager")` are deferred to the PA via `pio-antigravity_pio` MCP (no raw `pio`/`platformio`/`esptool` CLI commands invoked).
  - Hardware flash execution on a physical `esp32dev` was not performed.
