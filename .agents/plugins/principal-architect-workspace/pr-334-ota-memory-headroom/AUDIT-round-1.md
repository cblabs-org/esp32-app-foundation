---
schema_version: 1
pr_id: PR-334
github_pr: null
audit_round: 1
head_sha: b08c0242a26d479fdb0b8fedbccd4d88f077c130
auditor_harness: antigravity
verdict: APPROVED
findings: []
---

<!-- pa:audit pr_id=PR-334 round=1 head_sha=b08c0242a26d479fdb0b8fedbccd4d88f077c130 verdict=APPROVED blocking=0 major=0 minor=0 -->

# Cold-Firewall Audit — PR-334 (Round 1)

**Audit Verdict:** APPROVED (0 blocking, 0 major, 0 minor)
**PR:** `PR-334` (`feat/pr-334-ota-memory-headroom`, base: `feat/pr-333-ota-concurrency-events`)
**HEAD Audited:** `b08c0242a26d479fdb0b8fedbccd4d88f077c130`



## 1. Audit Scorecard

| Axis | Status | Assessment |
| :--- | :--- | :--- |
| `spec_alignment` | PASS | All `#320` PROGMEM pre-serialized `const char*` MCP schemas (retaining the legacy `const JsonDocument&` overload so `U8G2Display` stays untouched), streaming `tools/list` (`ArduinoJson::serialized`), and Serial input overflow `-32600` error handling match `WO-334.1` and `PROJECT.md` Part I. `#321` enables `CONFIG_SPIRAM_TRY_ALLOCATE_WIFI_LWIP=y` and `CONFIG_MBEDTLS_EXTERNAL_MEM_ALLOC=y` in `esp32s3nano` and `crowpanel-128-rotary` `sdkconfig.defaults` while preserving `CONFIG_BT_NIMBLE_MEM_ALLOC_MODE_INTERNAL=y` and DRAM stacks, and surfaces DRAM/PSRAM telemetry in `Application::_reportHeap()`. `#230` adds `ApplicationEvents::OTA_PREPARING`, `OTAUpdateManager` prepare/abort publishing, `DataManager` pause + idle TLS client release/resume, and `BLEManager` configurable `BLEOtaMode::Pause` vs `FullTeardown` (`esp_bt_mem_release(ESP_BT_MODE_BTDM)` + safe recovery reboot on abort). Developer docs (`performance-guide.md`, `ota-update-system.md`) accurately document `#320`, `#321`, and `#230`. |
| `invariants` | PASS | Zero Newlib-nano printf violations (`check_newlib_printf.py`); GRAVE-05 upheld (zero stored `std::function` members added; `EventBus` callbacks use static function pointer + `void* ctx`); `OTAUpdateManager::publishPreparing_()` enforces `static_assert` layout parity with `ApplicationEvents::OtaPreparingPayload`, updates `_preparingRing[4]` under `_stateMutex`, and publishes outside `_stateMutex`; `DataManager` unsubscribes in `setEventBus()` and `~DataManager()` and executes `releaseIdleClients_()` / `ensureClients_()` solely in worker-task context; `BLEManager` copies `OTA_PREPARING` flags via atomics in `_onOtaPreparing` and mutates stack/worker state only inside `tick()` under `lockState()`; include and doc/C++ sample linters pass cleanly. |
| `edge_cases` | PASS | `MCPToolEntry::getSchemaJson()` handles `nullptr`/empty `rawSchemaJson` and falls back to `kDefaultEmptySchemaJson`; `MCPServer::tick()` skips `\r`, handles `> 8192` bytes by clearing `_inputBuffer`, draining until `\n`, emitting JSON-RPC `-32600` (`id: null`), and recovering on subsequent lines; `OTAUpdateManager` `publishPreparing_()` is idempotent via `_otaPreparingActive`, emits `false` on every post-prepare failure/abort/30s-timeout path, never fires spuriously on early `0xE9` magic or missing-key rejections, and skips `false` on reboot success; `BLEManager` `FullTeardown` triggers only when `freeDram < threshold` (or `threshold == 0`), guards `resume()` and Step 2 with `!_otaBtMemReleased`, and guards `triggerOtaRecoveryReboot_()` with `!_otaRecoveryRebootTriggered` so reboot occurs once across `OTA_PREPARING(false)` + `OTA_PROGRESS(true, false)`. |
| `test_quality` | PASS | Comprehensive non-vacuous native GoogleTests cover `const char*` vs legacy `JsonDocument` tool schemas, streaming `tools/list` across ID types, `MockSerial` overflow `-32600` + recovery, `OTA_PREPARING` manual upload start/abort vs invalid-magic non-emission, `DataManager` pause/resume + `setEventBus(nullptr)`/replacement, and `BLEManager` config round-trip, `Pause`, `FullTeardown` above/below threshold, non-reinit guard, and single recovery reboot. `WO-334.3` also fixed the `DataManagerTest` `TearDown()` `setEventBus(nullptr)` cleanup so `test_dataManager` passes 71/71 cleanly. |
| `scope_hygiene` | PASS | All 32 code/stub/test/doc files in `git diff --name-only feat/pr-333-ota-concurrency-events..HEAD` lie strictly within `charter.allowed_modules` (plus 4 PA artifacts in `pr-334-ota-memory-headroom/`); zero exclusion-zone edits (`modules/U8G2Display/`, `modules/U8G2GLDisplay/`, `THIRD-PARTY-NOTICES.md`, `test/render/`, `docs/design_specification.md`, `README.md`, `scripts/deploy_release.py`, `modules/BLEManager/README.md`); `git status --porcelain` is clean. |



## 2. Findings

No blocking, major, or minor findings.



## 3. Verification Floor & Artifact Evidence

### Directly Executed Read-Only Checks (`HEAD` = `b08c0242a26d479fdb0b8fedbccd4d88f077c130`)
- `python3 scripts/check_newlib_printf.py`: **PASSED** (`check_newlib_printf: OK (0 violations)`).
- `pytest scripts/tests/`: **PASSED** (`202 passed in 1.76s`).
- `python3 scripts/doc_lint.py`: **PASSED** (exit code `0`).
- `python3 scripts/check_doc_cpp_samples.py`: **PASSED** (`36` files scanned, `51` contracts passed, `42` samples passed, `0 FAILED`).
- `python3 scripts/lint_includes.py`: **PASSED** (0 architectural boundary violations, 0 circular dependencies).
- `python3 scripts/run_web_tests.py`: **PASSED** (`[web-tests] All web tests passed (103 passed)`).
- `git status --porcelain`: **PASSED** (clean working tree, empty output).
- Generated `sdkconfig` verification: `sdkconfig.esp32s3nano` and `sdkconfig.crowpanel-128-rotary` contain `CONFIG_SPIRAM_TRY_ALLOCATE_WIFI_LWIP=y` and `CONFIG_MBEDTLS_EXTERNAL_MEM_ALLOC=y`; `sdkconfig.esp32s3nano_ble` contains `CONFIG_BT_NIMBLE_MEM_ALLOC_MODE_INTERNAL=y`, `CONFIG_SPIRAM_TRY_ALLOCATE_WIFI_LWIP=y`, and `CONFIG_MBEDTLS_EXTERNAL_MEM_ALLOC=y`.

### PIO Workspace Logs & Diff Inspection
- `git diff --stat feat/pr-333-ota-concurrency-events..HEAD`: 36 files changed (`2372` insertions, `455` deletions): 4 PA artifacts (`PROJECT.md`, `WO-334.{1,2,3}/WORKORDER.md`) and 32 source/header/sdkconfig/stub/test/doc files all within `charter.allowed_modules`.
- Native GoogleTest logs (`.pio-mcp-workspace/logs/test/test-2026-11-29T02-22-*.log`, post-`WO-334.3`):
  - `native:test_unit/test_mcpServer`: **81/81 passed**
  - `native:test_unit/test_otaUpdateManager`: **40/40 passed**
  - `native:test_unit/test_bleManager`: **71/71 passed**
  - `native:test_unit/test_dataManager`: **71/71 passed**
  - `native:test_unit/test_application`: **54/54 passed**
- Firmware build logs (`.pio-mcp-workspace/logs/build/build-2026-11-29T02-*.log`, post-`WO-334.2`, covering all 5 firmware environments in `platformio.ini`; note `esp32dev_ble` is not an environment in `platformio.ini`, while `esp32dev_ha` is):
  - `esp32s3nano`: **SUCCEEDED** (`02:05:40`)
  - `esp32s3nano_ble`: **SUCCEEDED** (`02:11:37`)
  - `esp32dev`: **SUCCEEDED** (`02:15:53`)
  - `crowpanel-128-rotary`: **SUCCEEDED** (`02:17:43`)
  - `esp32dev_ha`: **SUCCEEDED** (`02:20:27`)
- Live bench upload & serial capture logs (`.pio-mcp-workspace/logs/upload/upload-2026-11-29T02-10-20-188Z-473249aa.log`, `.pio-mcp-workspace/logs/serial/e3437993-d57d-42e6-bdbb-45b9c5de44c8.log`): `esp32s3nano` flashed cleanly to `/dev/cu.usbmodem101` and booted with `free_heap=8547879B dram=179419B dram_min=147064B` (local Wi-Fi credentials were unprovisioned on bench: `Precondition unsatisfied: WiFi Station`; full live HTTPS/upload OTA bench testing against local `v1.0.0-beta.5` remains a Step 6B / PA operational verification if Wi-Fi is provisioned).
