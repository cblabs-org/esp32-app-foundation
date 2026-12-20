# modules/WebServer (History)

## Invariants & contracts

### [docseed-3a628233] `BOARD_HTTP_MAX_OPEN_SOCKETS`: 4 (browser 2-3 + MCP 1; boards with more DRAM can override upward)
`contract · kind: semantic · anchors: modules/WebServer/WebServer.hpp · source_doc: docs/developer/extending-the-web-portal.md · evidence: doc:docs/developer/extending-the-web-portal.md`

### [docseed-525e9fe0] Returns **HTTP `400`** (NOT `413`), body contains `"Signature file required"`.
`invariant · kind: semantic · anchors: modules/WebServer/WebServer.cpp, lib/ConfigManifest/ConfigManifest.hpp, include/BUILD_VERSION.h · source_doc: docs/developer/ota-e2e-test-plan.md · evidence: doc:docs/developer/ota-e2e-test-plan.md`

### [docseed-7409a1a7] **HTTPS parity:** `WebServerManager::begin()` applies both `core_id` and `task_priority` to `_httpServer.config`, `_httpsServer->config`, and `_httpsServer->ssl_config.httpd` (because `PsychicHttpsServer` does not copy all fields from `config` into `ssl_config.httpd`).
`invariant · kind: semantic · anchors: modules/WebServer/WebServer.hpp · source_doc: docs/developer/performance-guide.md · evidence: doc:docs/developer/performance-guide.md`

### [docseed-78c8780f] Serial confirms `markAppValid()` succeeded (app blessed).
`invariant · kind: semantic · anchors: modules/WebServer/WebServer.cpp, lib/ConfigManifest/ConfigManifest.hpp, include/BUILD_VERSION.h · source_doc: docs/developer/ota-e2e-test-plan.md · evidence: doc:docs/developer/ota-e2e-test-plan.md`

### [docseed-7fca6f51] **HTTP Task Stack Must Remain Internal DRAM**: Never place the `httpd` task stack in PSRAM (`task_caps` must remain `MALLOC_CAP_INTERNAL`), because direct-upload OTA (`Update.write`) and LittleFS config saves execute directly on the `httpd` task thread.
`invariant · kind: semantic · anchors: modules/WebServer/WebServer.hpp · source_doc: docs/developer/performance-guide.md · evidence: doc:docs/developer/performance-guide.md`

### [docseed-89949e13] **Retiring Legacy Overrides**: Manual manipulation of `getServer().config.stack_size` or `max_open_sockets` is **retired**. Use `setHttpConfig()` or `board.h` macros instead. **Flash Safety Rule**: The HTTP task stack MUST remain in internal DRAM (`MALLOC_CAP_INTERNAL`). Do not place the HTTP server task stack in PSRAM, as direct-upload OTA writes execute on the HTTP task thread with the SPI fl...
`invariant · kind: semantic · anchors: modules/WebServer/WebServer.hpp · source_doc: docs/developer/extending-the-web-portal.md · evidence: doc:docs/developer/extending-the-web-portal.md`

### [docseed-9a38a997] Group tabs with a `parent` key under the respective parent dropdown/view (e.g., nesting "Status" as a sub-pill under the "System" tab).
`invariant · kind: semantic · anchors: modules/WebServer/WebServer.hpp, include/interfaces/IWebContributor.hpp · source_doc: docs/developer/extending-the-web-portal.md · evidence: doc:docs/developer/extending-the-web-portal.md`

### [docseed-b8caa301] Returns **HTTP `409 Conflict`** with JSON `code: "ota_boot_required"`.
`invariant · kind: semantic · anchors: include/types/BootMode.hpp, modules/WebServer/WebServer.cpp, lib/ConfigManifest/ConfigManifest.hpp, include/BUILD_VERSION.h · source_doc: docs/developer/ota-e2e-test-plan.md · evidence: doc:docs/developer/ota-e2e-test-plan.md`

### [docseed-cd3156bb] `GET /api/ble/status` confirms BLE returned to `Active` / advertising.
`invariant · kind: semantic · anchors: modules/WebServer/WebServer.cpp, lib/ConfigManifest/ConfigManifest.hpp, include/BUILD_VERSION.h · source_doc: docs/developer/ota-e2e-test-plan.md · evidence: doc:docs/developer/ota-e2e-test-plan.md`

### [docseed-ce338787] **Cooperative yield on CPU 0:** `modules/WebServer/WebServer.cpp` calls `yieldAfterHttpResponse()` — which invokes `vTaskDelay(1)` (1 ms at `CONFIG_FREERTOS_HZ=1000`, guarded by `#ifdef ESP_PLATFORM`) — after serving static gzip assets via `serveGzipAssetWithYield()` (built-in portal JS/CSS and consumer branding assets) and after releasing `activeHighMemRequests` on `/` and `/api/system`. T...
`invariant · kind: semantic · anchors: modules/WebServer/WebServer.cpp · source_doc: docs/developer/performance-guide.md · evidence: doc:docs/developer/performance-guide.md`

### [docseed-e6a3beee] BLE resumes cleanly; device remains on `app0` (`Version A`).
`invariant · kind: semantic · anchors: modules/WebServer/WebServer.cpp, lib/ConfigManifest/ConfigManifest.hpp, include/BUILD_VERSION.h · source_doc: docs/developer/ota-e2e-test-plan.md · evidence: doc:docs/developer/ota-e2e-test-plan.md`

### [docseed-f3b1ad21] Serial shows `Update.abort()` and `OTA preparing=0`.
`invariant · kind: semantic · anchors: modules/WebServer/WebServer.cpp, lib/ConfigManifest/ConfigManifest.hpp, include/BUILD_VERSION.h · source_doc: docs/developer/ota-e2e-test-plan.md · evidence: doc:docs/developer/ota-e2e-test-plan.md`

### [docseed-fb6ce576] **Watchdog integrity:** `CONFIG_ESP_TASK_WDT_CHECK_IDLE_TASK_CPU0=y` and `CONFIG_ESP_TASK_WDT_CHECK_IDLE_TASK_CPU1=y` remain enabled; the Task Watchdog is never disabled or lengthened to mask stalls.
`invariant · kind: semantic · anchors: modules/WebServer/WebServer.hpp, hardware/_common/board_contract.h · source_doc: docs/developer/performance-guide.md · evidence: doc:docs/developer/performance-guide.md`

## Ruled out, failure signatures and gotchas

### [docseed-26b52c69] `POST /api/ota {"action":"status"}` reports `state: "error"` and `lastError`; BLE returns to `Active` / advertising.
`failure-signature · kind: procedural · anchors: include/types/BootMode.hpp, modules/WebServer/WebServer.cpp, lib/ConfigManifest/ConfigManifest.hpp, include/BUILD_VERSION.h · source_doc: docs/developer/ota-e2e-test-plan.md · evidence: doc:docs/developer/ota-e2e-test-plan.md`

### [docseed-885e0ee8] `POST /api/ota {"action":"status"}` reports `state: "error"` and `lastError`.
`failure-signature · kind: procedural · anchors: modules/WebServer/WebServer.cpp, lib/ConfigManifest/ConfigManifest.hpp, include/BUILD_VERSION.h · source_doc: docs/developer/ota-e2e-test-plan.md · evidence: doc:docs/developer/ota-e2e-test-plan.md`

## Procedures / Recipes

### [docseed-49164f60] While an upload (or Phase 3 pull-OTA) is mid-stream, fire a second request from another terminal: (`curl -i -X POST http://$DEVICE_IP/api/ota -H 'Content-Type: application/json' -d '{"action":"install"}'`)
`recipe · kind: procedural · anchors: include/types/BootMode.hpp, modules/WebServer/WebServer.cpp, lib/ConfigManifest/ConfigManifest.hpp, include/BUILD_VERSION.h · source_doc: docs/developer/ota-e2e-test-plan.md · evidence: doc:docs/developer/ota-e2e-test-plan.md`

### [docseed-52539f62] 1A — Negative: Missing Signature: `curl -i -F "firmware=@firmware-B.bin" http://$DEVICE_IP/api/ota/upload`
`recipe · kind: procedural · anchors: modules/WebServer/WebServer.cpp, lib/ConfigManifest/ConfigManifest.hpp, include/BUILD_VERSION.h · source_doc: docs/developer/ota-e2e-test-plan.md · evidence: doc:docs/developer/ota-e2e-test-plan.md`

### [docseed-8e7e9d9a] 1C — Positive: Immediate Valid Retry (`app0` → `app1`): `curl -i -F "firmware=@firmware-B.bin" -F "signature=@firmware-B.bin.sig" http://$DEVICE_IP/api/ota/upload`
`recipe · kind: procedural · anchors: modules/WebServer/WebServer.cpp, lib/ConfigManifest/ConfigManifest.hpp, include/BUILD_VERSION.h · source_doc: docs/developer/ota-e2e-test-plan.md · evidence: doc:docs/developer/ota-e2e-test-plan.md`

### [docseed-8fbbd8ed] 1D — Concurrency Guard (`HTTP 409`): `curl -i -X POST http://$DEVICE_IP/api/ota -H 'Content-Type: application/json' -d '{"action":"install"}'`
`recipe · kind: procedural · anchors: modules/WebServer/WebServer.cpp, lib/ConfigManifest/ConfigManifest.hpp, include/BUILD_VERSION.h · source_doc: docs/developer/ota-e2e-test-plan.md · evidence: doc:docs/developer/ota-e2e-test-plan.md`

### [docseed-b53becac] 1B — Negative: Corrupted Signature: `curl -i -F "firmware=@firmware-B.bin" -F "signature=@bad.sig" http://$DEVICE_IP/api/ota/upload`
`recipe · kind: procedural · anchors: modules/WebServer/WebServer.cpp, lib/ConfigManifest/ConfigManifest.hpp, include/BUILD_VERSION.h · source_doc: docs/developer/ota-e2e-test-plan.md · evidence: doc:docs/developer/ota-e2e-test-plan.md`

### [docseed-c980d976] 1A — Normal-Boot Upload Gate (`HTTP 409`): `curl -i -F "firmware=@firmware-B.bin" -F "signature=@firmware-B.bin.sig" http://$DEVICE_IP/api/ota/upload`
`recipe · kind: procedural · anchors: include/types/BootMode.hpp, modules/WebServer/WebServer.cpp, lib/ConfigManifest/ConfigManifest.hpp, include/BUILD_VERSION.h · source_doc: docs/developer/ota-e2e-test-plan.md · evidence: doc:docs/developer/ota-e2e-test-plan.md`
