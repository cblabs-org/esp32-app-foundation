---
schema_version: 1
charter:
  pr_id: PR-334
  programme_id: prog-ota-stabilisation
  slug: pr-334-ota-memory-headroom
  title: 'perf(mcp,ota,s3): PROGMEM MCP schemas (#320), ESP32-S3 PSRAM TLS/lwIP offload
    (#321), and OTA unload/prep (#230)'
  branch: feat/pr-334-ota-memory-headroom
  base_branch: feat/pr-333-ota-concurrency-events
  depends_on:
  - PR-333
  allowed_modules:
  - hardware/esp32s3nano/sdkconfig.defaults
  - hardware/crowpanel-128-rotary/sdkconfig.defaults
  - include/interfaces/IMCPContributor.hpp
  - lib/DisplayServiceHelper/DisplayServiceHelper.cpp
  - modules/MCPServer/
  - modules/OTAUpdateManager/
  - modules/BLEManager/
  - modules/DataManager/
  - modules/Application/Application.hpp
  - modules/Application/Application.cpp
  - modules/WifiManager/WifiManager.cpp
  - modules/ConfigManager/ConfigManager.cpp
  - modules/KeyManager/KeyManager.cpp
  - modules/HomeAssistant/HomeAssistant.cpp
  - modules/AuditModule/AuditModule.cpp
  - modules/LVGLDisplay/LVGLDisplay.cpp
  - modules/EncoderModule/EncoderModule.cpp
  - modules/ButtonModule/ButtonModule.cpp
  - test/stubs/
  - test/test_unit/test_mcpServer/
  - test/test_unit/test_otaUpdateManager/
  - test/test_unit/test_bleManager/
  - test/test_unit/test_dataManager/
  - docs/developer/performance-guide.md
  - docs/developer/ota-update-system.md
  required_skills:
  - embedded-systems
  - framework-expert
  - pio-antigravity
  verification_floor:
  - python3 scripts/check_newlib_printf.py && pytest scripts/tests/ && python3 scripts/doc_lint.py
    && python3 scripts/check_doc_cpp_samples.py && python3 scripts/run_web_tests.py
  charter_locked: true
  charter_hash: a0807f62ddc9d44249d08e2a691eeb96b7ef07b00aff96d595ce772824d12891
status: PLANNED
approved_at: null
github_pr: null
work_orders: []
---

# PR-334 — perf(mcp,ota,s3): PROGMEM MCP schemas (#320), ESP32-S3 PSRAM TLS/lwIP offload (#321), and OTA unload/prep (#230)

## 1. PR Charter: Scope, Goals, & Non-Goals

### Scope & Goals
Deliver sufficient internal DRAM headroom for TLS OTA alongside BLE/DataManager/LVGL/MCP on ESP32-S3-Nano boards (including Echenon `ex3-waveshare-nano`) and validate end-to-end on live hardware:
1. **Resolve `#320` (PROGMEM Pre-Serialized MCP Schemas & Streaming Serialization):**
   - Add `MCPToolRegistry::addTool(name, description, const char* inputSchemaJson, handler, context, mutatesState)` overload storing flash-resident JSON string pointers with zero per-tool `JsonDocument` heap allocation; retain the legacy `const JsonDocument&` overload for backwards compatibility (covering external consumers and `U8G2Display` outside this PR).
   - Migrate `MCPBuiltinTools` and all in-scope module MCP contributors (`OTAUpdateManager`, `WifiManager`, `ConfigManager`, `KeyManager`, `BLEManager`, `HomeAssistant`, `AuditModule`, `LVGLDisplay`, `EncoderModule`, `ButtonModule`, `DisplayServiceHelper`) to pre-serialized static JSON schema literals.
   - Optimize `MCPServer` `tools/list` response building (e.g. `ArduinoJson::serialized(tool->rawSchemaJson)` + avoiding full duplicate `JsonDocument` copies) and return an explicit JSON-RPC error response on Serial input buffer overflow instead of silent drop.
2. **Resolve `#321` (ESP32-S3 PSRAM TLS/lwIP Offload & Flash-Safety Verification):**
   - Enable `CONFIG_SPIRAM_TRY_ALLOCATE_WIFI_LWIP=y` and `CONFIG_MBEDTLS_EXTERNAL_MEM_ALLOC=y` in `hardware/esp32s3nano/sdkconfig.defaults` and `hardware/crowpanel-128-rotary/sdkconfig.defaults`.
   - Keep `CONFIG_BT_NIMBLE_MEM_ALLOC_MODE_INTERNAL=y` and keep `httpd`, `ota_worker`, `DataManager`, `Audit`, and `loopTask` stacks in internal DRAM so SPI flash erase/write operations (LittleFS + `esp_ota_write`) remain 100% XIP-cache-safe.
3. **Resolve `#230` (OTA Memory Preparation / Module Unloading Coordinator):**
   - Add `ApplicationEvents::OTA_PREPARING` (under `#ifdef WITH_OTA`, with payload indicating prepare-start vs abort-resume) published once an OTA download/upload flash cycle is confirmed (before opening TLS stream / flash write).
   - `DataManager` handles `OTA_PREPARING` by pausing scheduled worker fetches and releasing idle TLS client buffers for the duration of OTA, resuming cleanly if OTA aborts/fails.
   - `BLEManager` supports configurable OTA memory-liberation mode (`Pause` default vs `FullTeardown` when internal DRAM is below configurable threshold, invoking `BLEStack::deinit()` + `esp_bt_mem_release(ESP_BT_MODE_BTDM)` to reclaim ~69 KB DRAM prior to reboot; if OTA fails after permanent BT controller memory release, avoid re-init crash and trigger safe reboot/recovery).
4. **Multi-Env Compilation & Live Hardware Verification (`/dev/cu.usbmodem101`):**
   - Build all root firmware environments (`esp32s3nano`, `esp32s3nano_ble`, `esp32dev`, `esp32dev_ble`, `crowpanel-128-rotary`) via `pio_build`.
   - If `/dev/cu.usbmodem101` matches an ESP32-S3-Nano target (`esp32s3nano`), create a local-only beta tag (`python3 scripts/next_version.py --channel beta --tag` without `--push`), rebuild, flash via `pio_flash`, and verify on live hardware: internal DRAM/PSRAM telemetry (`system_info`), `esp_app_desc_t.version == BUILD_VERSION`, LittleFS persistence + HTTPS `ota_check_now` under `#321` PSRAM settings, and `POST /api/ota/upload` non-413 rejection + second-attempt recovery.

### Non-Goals
- Do NOT touch `modules/U8G2Display/` or `modules/U8G2GLDisplay/` (`#292` exclusion zone) — those keep working via the backwards-compatible `JsonDocument` `addTool` overload.
- Do NOT modify `scripts/deploy_release.py` (`PR-335`) or push any git tags to remote remotes.

## 2. Architectural Requirements, Cross-PR Interfaces, & Required Skills/Tools

- **Build & Hardware Tooling:** Use `pio-antigravity_pio` MCP tools (`pio_build`, `pio_test`, `pio_size_report`, `pio_flash`, `pio_serial_monitor`, `pio_devices`) for all builds/tests/hardware operations. Respect `flash-tag-gate` (`Tag → Build → Flash`) using a local-only beta tag (`v1.0.0-beta.5`+ without `--push`).
- **SPI Flash Cache Safety:** Never move FreeRTOS task stacks that perform LittleFS or OTA flash writes into PSRAM; only `lwIP`/`WiFi` (via `TRY_ALLOCATE`) and `mbedTLS` dynamic buffers use PSRAM.
- **Newlib-Nano & GRAVE-05:** Strictly zero `%zu`/`%llu`/`PRI*64` and zero `std::function`.

## 3. Implementation Plan & Work Order Breakdown

## 4. Outcome & Session Log
