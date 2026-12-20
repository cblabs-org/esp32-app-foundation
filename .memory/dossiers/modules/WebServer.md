# modules/WebServer

## Invariants & contracts

### [docseed-00c42c29] Auth enforcement for `/api/` paths is handled centrally — your handlers don't need to check authentication.
`invariant · kind: semantic · anchors: include/interfaces/IWebContributor.hpp, modules/WebServer/WebServer.hpp, template-app/src/MyApp.hpp, platformio.ini, template-app · source_doc: docs/developer/sample-app-walkthrough.md · evidence: doc:docs/developer/sample-app-walkthrough.md`

### [docseed-00c69111] `GET /weather.js` — serves a **complete embedded JavaScript web UI** (~300 lines)
`invariant · kind: semantic · anchors: include/interfaces/IWebContributor.hpp, modules/WebServer/WebServer.hpp · source_doc: docs/developer/sample-app-walkthrough.md · evidence: doc:docs/developer/sample-app-walkthrough.md`

### [docseed-00fc801c] **`registerRoutes(PsychicHttpServer& server)`**: Installs HTTP route handlers on the underlying `PsychicHttpServer`. Global authentication middleware automatically enforces portal auth for `/api/` endpoints.
`invariant · kind: semantic · anchors: modules/WebServer/WebServer.hpp · source_doc: docs/design_specification.md · evidence: doc:docs/design_specification.md`

### [docseed-030d6c20] **Max Open Sockets**: Default is **7** (`HTTPD_DEFAULT_CONFIG`), not 9.
`invariant · kind: semantic · anchors: modules/WebServer/WebServer.hpp · source_doc: docs/developer/performance-guide.md · evidence: doc:docs/developer/performance-guide.md`

### [docseed-05e0ea51] Third-party library interfaces requiring `std::function` (e.g., `PsychicHttpRequestCallback` in `PsychicHttpServer`).
`contract · kind: semantic · anchors: modules/WebServer/WebServer.hpp · source_doc: docs/design_specification.md · evidence: doc:docs/design_specification.md`

### [docseed-09f8b352] In maintenance boot, `GET /api/ble/status` (or serial log) confirms BLE is `Disabled` (`bleInUse() == false`).
`invariant · kind: semantic · anchors: include/types/BootMode.hpp, modules/WebServer/WebServer.cpp, lib/ConfigManifest/ConfigManifest.hpp, include/BUILD_VERSION.h · source_doc: docs/developer/ota-e2e-test-plan.md · evidence: doc:docs/developer/ota-e2e-test-plan.md`

### [docseed-0cccfe56] **`window.renderSignalBars(rssi)`** — Generates an inline SVG signal strength icon (0–4 bars) wrapped in a `<span class="signal-bars" aria-label="Signal: N of 4 bars">` container.
`invariant · kind: semantic · anchors: include/interfaces/IWebContributor.hpp, modules/WebServer/WebServer.hpp, template-app/src/MyApp.cpp, modules/AuthManager/AuthManager.hpp · source_doc: docs/developer/extending-the-web-portal.md · evidence: doc:docs/developer/extending-the-web-portal.md`

### [docseed-1a96771d] `IWebContributor` → `registerWebContributor(module)`
`invariant · kind: semantic · anchors: include/interfaces/IWebContributor.hpp, modules/WebServer/WebServer.hpp · source_doc: docs/design_specification.md · evidence: doc:docs/design_specification.md`

### [docseed-1d4489de] **Return BARE geometry only** — `<path d="..."/>`, `<circle .../>`, `<rect .../>` with **no** `stroke`, `stroke-width`, `fill`, or `stroke-linecap` attributes. Any such attributes on inner elements silently override the wrapper and break the design system's mandated 2px Feather stroke weight. **Correct:** `"<path d=\"M14 14.76V3.5a2.5 2.5 0 0 0-5 0v11.26a4.5 4.5 0 1 0 5 0z\"/>"` **Incorrect:*...
`invariant · kind: semantic · anchors: include/interfaces/IWebContributor.hpp, modules/WebServer/WebServer.hpp · source_doc: docs/developer/extending-the-web-portal.md · evidence: doc:docs/developer/extending-the-web-portal.md`

### [docseed-216bfb6a] **Every save must produce user feedback.** A silent save (no toast, no overlay) is a policy violation. Use `window.showToast()` for transient feedback and `window.showRebootOverlay()` for reboot paths.
`invariant · kind: semantic · anchors: include/interfaces/IWebContributor.hpp, modules/WebServer/WebServer.hpp, template-app/src/MyApp.cpp, modules/AuthManager/AuthManager.hpp · source_doc: docs/developer/extending-the-web-portal.md · evidence: doc:docs/developer/extending-the-web-portal.md`

### [docseed-21be32aa] **`getApiPrefix()`**: Returns the route prefix (e.g. `"/api/mcp"`) used by the web server's body-size middleware to match incoming POST/PUT requests.
`invariant · kind: semantic · anchors: include/interfaces/IWebContributor.hpp, modules/WebServer/WebServer.hpp · source_doc: docs/design_specification.md · evidence: doc:docs/design_specification.md`

### [docseed-257a8017] **Resource Constraints:** Always parse JSON bodies safely. If payload size is large, verify memory heap space prior to allocations to avoid low-memory conditions.
`contract · kind: semantic · anchors: include/interfaces/IWebContributor.hpp, modules/WebServer/WebServer.hpp, template-app/src/MyApp.cpp, modules/AuthManager/AuthManager.hpp · source_doc: docs/developer/extending-the-web-portal.md · evidence: doc:docs/developer/extending-the-web-portal.md`

### [docseed-2919f7ee] **HTTP Task Stack Must Remain Internal DRAM**: Never place the `httpd` task stack in PSRAM (`task_caps` must remain `MALLOC_CAP_INTERNAL`), because direct-upload OTA (`Update.write`) and LittleFS config saves execute directly on the `httpd` task thread.
`invariant · kind: semantic · anchors: modules/WebServer/WebServer.hpp · source_doc: docs/developer/performance-guide.md · evidence: doc:docs/developer/performance-guide.md`

### [docseed-38959112] **Canonical Containers:** For structural card containers, use the `.card` class (e.g., `<div class="card">`). The legacy `<article>` tag is still supported for backward compatibility but `.card` is the modern standard.
`invariant · kind: semantic · anchors: include/interfaces/IWebContributor.hpp, modules/WebServer/WebServer.hpp, template-app/src/MyApp.cpp, modules/AuthManager/AuthManager.hpp · source_doc: docs/developer/extending-the-web-portal.md · evidence: doc:docs/developer/extending-the-web-portal.md`

### [docseed-3c0ec647] **Single HTTP Task**: Exactly **one** httpd server task runs all HTTP handlers synchronously.
`invariant · kind: semantic · anchors: modules/WebServer/WebServer.hpp · source_doc: docs/developer/performance-guide.md · evidence: doc:docs/developer/performance-guide.md`

### [docseed-3c5a95d8] Groups tabs with a `parent` key under the respective parent dropdown/view (e.g., nesting "Status" as a sub-pill under the "System" tab).
`invariant · kind: semantic · anchors: modules/WebServer/WebServer.hpp, include/interfaces/IWebContributor.hpp · source_doc: docs/developer/extending-the-web-portal.md · evidence: doc:docs/developer/extending-the-web-portal.md`

### [docseed-3cc6db54] **Heap Guard Semaphore:** `WebServerManager` maintains an atomic counter of concurrent high-memory requests (`MAX_CONCURRENT_HIGH_MEM = 2`). If concurrency exceeds this limit or the largest free DRAM block drops below `HEAP_GUARD_MIN_BLOCK_BYTES` (16 KB), incoming requests receive HTTP 503 "Low memory — retry".
`invariant · kind: semantic · anchors: modules/WebServer/WebServer.hpp · source_doc: docs/design_specification.md · evidence: doc:docs/design_specification.md`

### [docseed-3d105104] `/api/ota/upload` without `.sig` (or with a wrong-length `.sig`, `!= 256` bytes for RSA-2048) is rejected at `.bin` `index == 0` **before** `Update.begin()` (zero flash erase/write — `Update.abort()` is not needed for a rejected pre-`begin()` upload), returns **HTTP `400`** (NOT `413`) with body containing `"Signature file required"` or `"Invalid signature length (expected 256 bytes)"`, write...
`invariant · kind: semantic · anchors: include/types/BootMode.hpp, modules/WebServer/WebServer.cpp, lib/ConfigManifest/ConfigManifest.hpp, include/BUILD_VERSION.h · source_doc: docs/developer/ota-e2e-test-plan.md · evidence: doc:docs/developer/ota-e2e-test-plan.md`

### [docseed-3dcc34bc] Serial confirms `Update.begin()` was **never** called and `app0` remains untouched.
`invariant · kind: semantic · anchors: include/types/BootMode.hpp, modules/WebServer/WebServer.cpp, lib/ConfigManifest/ConfigManifest.hpp, include/BUILD_VERSION.h · source_doc: docs/developer/ota-e2e-test-plan.md · evidence: doc:docs/developer/ota-e2e-test-plan.md`

### [docseed-43ba6bc6] `registerRoutes()` is called **once** during boot — register all your routes here.
`invariant · kind: semantic · anchors: include/interfaces/IWebContributor.hpp, modules/WebServer/WebServer.hpp, template-app/src/MyApp.hpp, platformio.ini, template-app · source_doc: docs/developer/sample-app-walkthrough.md · evidence: doc:docs/developer/sample-app-walkthrough.md`

### [docseed-465a9730] **Payload Format:** Request and response payloads must utilize the `application/json` mime type.
`contract · kind: semantic · anchors: include/interfaces/IWebContributor.hpp, modules/WebServer/WebServer.hpp, template-app/src/MyApp.cpp, modules/AuthManager/AuthManager.hpp · source_doc: docs/developer/extending-the-web-portal.md · evidence: doc:docs/developer/extending-the-web-portal.md`

### [docseed-47bc61ec] **Footprint**: The total static HTTP infrastructure footprint is ~8–10 KB (task stack + socket control structures).
`invariant · kind: semantic · anchors: modules/WebServer/WebServer.hpp · source_doc: docs/developer/performance-guide.md · evidence: doc:docs/developer/performance-guide.md`

### [docseed-4dffc475] **`window.armButton(button, action, timeout)`** — Armed confirmation pattern. First click arms the button, second click within timeout executes the action.
`invariant · kind: semantic · anchors: include/interfaces/IWebContributor.hpp, modules/WebServer/WebServer.hpp, template-app/src/MyApp.cpp, modules/AuthManager/AuthManager.hpp · source_doc: docs/developer/extending-the-web-portal.md · evidence: doc:docs/developer/extending-the-web-portal.md`

### [docseed-4ef3965c] **PsychicHttp Routing**: All HTTP endpoints use `PsychicHttpServer` (`PsychicRequest*`, `PsychicResponse*`) and register navigation tabs via `ITabRegistry`.
`invariant · kind: semantic · anchors: modules/WebServer/WebServer.hpp, include/interfaces/ITabRegistry.hpp · source_doc: docs/design_specification.md · evidence: doc:docs/design_specification.md`

### [docseed-56a66009] `BOARD_HTTP_MAX_OPEN_SOCKETS`: `4` fallback (`esp32dev`), `6` on PSRAM S3 boards (`esp32s3nano`, `crowpanel-128-rotary`)
`contract · kind: semantic · anchors: modules/WebServer/WebServer.hpp · source_doc: docs/developer/extending-the-web-portal.md · evidence: doc:docs/developer/extending-the-web-portal.md`

### [docseed-5acb3de8] Returns **HTTP `200`** (`"Firmware verified and flashed — rebooting"`).
`invariant · kind: semantic · anchors: include/types/BootMode.hpp, modules/WebServer/WebServer.cpp, lib/ConfigManifest/ConfigManifest.hpp, include/BUILD_VERSION.h · source_doc: docs/developer/ota-e2e-test-plan.md · evidence: doc:docs/developer/ota-e2e-test-plan.md`

### [docseed-5cf06983] `BOARD_HTTP_STACK_SIZE`: 8192 bytes (8 KB)
`contract · kind: semantic · anchors: modules/WebServer/WebServer.hpp · source_doc: docs/developer/extending-the-web-portal.md · evidence: doc:docs/developer/extending-the-web-portal.md`

### [docseed-642b1600] Wrap the implementation in `#ifdef ESP_PLATFORM` / `#else` guards for host testing:
`invariant · kind: semantic · anchors: include/interfaces/IWebContributor.hpp, modules/WebServer/WebServer.hpp, template-app/src/MyApp.hpp, platformio.ini, template-app · source_doc: docs/developer/sample-app-walkthrough.md · evidence: doc:docs/developer/sample-app-walkthrough.md`

### [docseed-644e64fa] **Single-worker `httpd` note (`#359` Option A):** Because `httpd` runs a **single worker task** (no second worker added on no-PSRAM boards), concurrent HTTP requests arriving **during an active streaming multipart upload** may queue or time out while the worker is executing `onUpload` → `Update.write()`. The Web Portal relies on `ota.js` client-side button disabling to avoid overlapping reque...
`invariant · kind: semantic · anchors: include/types/BootMode.hpp, modules/WebServer/WebServer.cpp, lib/ConfigManifest/ConfigManifest.hpp, include/BUILD_VERSION.h · source_doc: docs/developer/ota-e2e-test-plan.md · evidence: doc:docs/developer/ota-e2e-test-plan.md`

### [docseed-66f3a1cd] Renders top-level entries (no `parent` field) in the bottom-nav bar.
`invariant · kind: semantic · anchors: modules/WebServer/WebServer.hpp, include/interfaces/IWebContributor.hpp · source_doc: docs/developer/extending-the-web-portal.md · evidence: doc:docs/developer/extending-the-web-portal.md`

### [docseed-674bb10a] **No Async Worker Pool**: There is no pool of 8 async workers (no 32 KB pool overhead).
`invariant · kind: semantic · anchors: modules/WebServer/WebServer.hpp · source_doc: docs/developer/performance-guide.md · evidence: doc:docs/developer/performance-guide.md`

### [docseed-6945f8ea] **`registerTabs(ITabRegistry& registry)`**: Declares navigation tabs in the web portal via the `ITabRegistry` visitor pattern. Modules with no visible UI provide an empty implementation.
`invariant · kind: semantic · anchors: include/interfaces/ITabRegistry.hpp, modules/WebServer/WebServer.hpp · source_doc: docs/design_specification.md · evidence: doc:docs/design_specification.md`

### [docseed-6d4fb171] Registers its own web portal routes and navigation tabs (via `IWebContributor` and `ITabRegistry`)
`invariant · kind: semantic · anchors: include/interfaces/IWebContributor.hpp, modules/WebServer/WebServer.hpp, include/interfaces/ITabRegistry.hpp · source_doc: docs/design_specification.md · evidence: doc:docs/design_specification.md`

### [docseed-709c763b] `HTTP_GET` for queries (e.g., retrieving status or reading variables).
`contract · kind: semantic · anchors: include/interfaces/IWebContributor.hpp, modules/WebServer/WebServer.hpp, template-app/src/MyApp.cpp, modules/AuthManager/AuthManager.hpp · source_doc: docs/developer/extending-the-web-portal.md · evidence: doc:docs/developer/extending-the-web-portal.md`

### [docseed-7409a1a7] **HTTPS parity:** `WebServerManager::begin()` applies both `core_id` and `task_priority` to `_httpServer.config`, `_httpsServer->config`, and `_httpsServer->ssl_config.httpd` (because `PsychicHttpsServer` does not copy all fields from `config` into `ssl_config.httpd`).
`invariant · kind: semantic · anchors: modules/WebServer/WebServer.hpp · source_doc: docs/developer/performance-guide.md · evidence: doc:docs/developer/performance-guide.md`

### [docseed-74437589] `IBootReporter`, `IDisplayModule`, `IWebContributor`, `ITabRegistry`
`contract · kind: semantic · anchors: include/interfaces/IBootReporter.hpp, include/interfaces/IDisplayModule.hpp, include/interfaces/IWebContributor.hpp, modules/WebServer/WebServer.hpp, include/interfaces/ITabRegistry.hpp · source_doc: docs/design_specification.md · evidence: doc:docs/design_specification.md`

### [docseed-78c5e145] Returns **HTTP `409 Conflict`** with JSON `code: "ota_boot_required"` and `Connection: close`.
`invariant · kind: semantic · anchors: include/types/BootMode.hpp, modules/WebServer/WebServer.cpp, lib/ConfigManifest/ConfigManifest.hpp, include/BUILD_VERSION.h · source_doc: docs/developer/ota-e2e-test-plan.md · evidence: doc:docs/developer/ota-e2e-test-plan.md`

### [docseed-79dddd66] **Pass Criteria (Corrupted Signature):**
`invariant · kind: semantic · anchors: include/types/BootMode.hpp, modules/WebServer/WebServer.cpp, lib/ConfigManifest/ConfigManifest.hpp, include/BUILD_VERSION.h · source_doc: docs/developer/ota-e2e-test-plan.md · evidence: doc:docs/developer/ota-e2e-test-plan.md`

### [docseed-7a593802] `GET /api/ble/status` reports `Active` / advertising; Wi-Fi STA and saved config remain intact.
`invariant · kind: semantic · anchors: include/types/BootMode.hpp, modules/WebServer/WebServer.cpp, lib/ConfigManifest/ConfigManifest.hpp, include/BUILD_VERSION.h · source_doc: docs/developer/ota-e2e-test-plan.md · evidence: doc:docs/developer/ota-e2e-test-plan.md`

### [docseed-7b2d96d4] **Status Dashboard**: Live state dot, device name, real-time advertising PDU byte-budget meters, hex dumps of raw advertising packets, active peripheral connections, and queue drop diagnostics.
`invariant · kind: semantic · anchors: include/interfaces/IWebContributor.hpp, modules/WebServer/WebServer.hpp, modules/BLEManager/BLEManager.hpp · source_doc: docs/developer/bluetooth.md · evidence: doc:docs/developer/bluetooth.md`

### [docseed-7f1415de] *(Optional timeout check)* Call `POST /api/ota {"action":"prepareUpload"}` and send no upload for **120 s**:
`invariant · kind: semantic · anchors: include/types/BootMode.hpp, modules/WebServer/WebServer.cpp, lib/ConfigManifest/ConfigManifest.hpp, include/BUILD_VERSION.h · source_doc: docs/developer/ota-e2e-test-plan.md · evidence: doc:docs/developer/ota-e2e-test-plan.md`

### [docseed-85d36edb] **A11y:** Interactive cards MUST use `role="button"` or be wrapped in `<a>`/`<button>` elements with keyboard accessibility (`tabindex="0"` if non-button). Empty state cards acting as "add new" MUST include `aria-label="Add new item"`.
`invariant · kind: semantic · anchors: include/interfaces/IWebContributor.hpp, modules/WebServer/WebServer.hpp, template-app/src/MyApp.cpp, modules/AuthManager/AuthManager.hpp · source_doc: docs/developer/extending-the-web-portal.md · evidence: doc:docs/developer/extending-the-web-portal.md`

### [docseed-86e0a015] **HTML ID Scoping Rule:** All element IDs must be prefixed with your module name to avoid collisions with other tabs loaded into the same SPA DOM. Use `id="myapp-save-btn"` — never `id="save-btn"`. Multiple tabs coexist in a single HTML document, so unprefixed IDs will clash.
`invariant · kind: semantic · anchors: include/interfaces/IWebContributor.hpp, modules/WebServer/WebServer.hpp, template-app/src/MyApp.cpp, modules/AuthManager/AuthManager.hpp · source_doc: docs/developer/extending-the-web-portal.md · evidence: doc:docs/developer/extending-the-web-portal.md`

### [docseed-88a28398] **`.info-row`** — Read-only key-value data display (label left, value right, bottom divider).
`invariant · kind: semantic · anchors: include/interfaces/IWebContributor.hpp, modules/WebServer/WebServer.hpp, template-app/src/MyApp.cpp, modules/AuthManager/AuthManager.hpp · source_doc: docs/developer/extending-the-web-portal.md · evidence: doc:docs/developer/extending-the-web-portal.md`

### [docseed-8a36218a] Sorts all entries based on the `order` key.
`invariant · kind: semantic · anchors: modules/WebServer/WebServer.hpp, include/interfaces/IWebContributor.hpp · source_doc: docs/developer/extending-the-web-portal.md · evidence: doc:docs/developer/extending-the-web-portal.md`

### [docseed-8c4179da] **A11y:** Must include `aria-label="Close"` for screen reader accessibility.
`invariant · kind: semantic · anchors: include/interfaces/IWebContributor.hpp, modules/WebServer/WebServer.hpp, template-app/src/MyApp.cpp, modules/AuthManager/AuthManager.hpp · source_doc: docs/developer/extending-the-web-portal.md · evidence: doc:docs/developer/extending-the-web-portal.md`

### [docseed-8e27ab55] Loads each tab's script (the `script` field, e.g. `/weather.js`) over HTTP and binds click handlers that dispatch the `tab-changed` event so the loaded script renders its container.
`invariant · kind: semantic · anchors: modules/WebServer/WebServer.hpp, include/interfaces/IWebContributor.hpp · source_doc: docs/developer/extending-the-web-portal.md · evidence: doc:docs/developer/extending-the-web-portal.md`

### [docseed-97e16a92] Derives each tab's DOM container ID (`<div id="tab-...">`), `tab-changed` event `e.detail`, and sub-pill ID (`#pill-...`) from `name` by replacing non-alphanumeric runs with `-` and trimming leading/trailing hyphens: `'tab-' + name.toLowerCase().replace(/[^a-z0-9]+/g, '-').replace(/^-|-$/g, '')` (for example, `'Intervals.icu'` -> `'tab-intervals-icu'`).
`invariant · kind: semantic · anchors: modules/WebServer/WebServer.hpp, include/interfaces/IWebContributor.hpp · source_doc: docs/developer/extending-the-web-portal.md · evidence: doc:docs/developer/extending-the-web-portal.md`

### [docseed-ad283e43] **`window.showRebootOverlay(message, subMessage)`** — Full-screen overlay with spinner and reconnection polling. Auto-reloads the page when the device comes back online.
`invariant · kind: semantic · anchors: include/interfaces/IWebContributor.hpp, modules/WebServer/WebServer.hpp, template-app/src/MyApp.cpp, modules/AuthManager/AuthManager.hpp · source_doc: docs/developer/extending-the-web-portal.md · evidence: doc:docs/developer/extending-the-web-portal.md`

### [docseed-b386cde6] **A11y:** Input element MUST link to the feedback element via `aria-describedby="<id>"`.
`invariant · kind: semantic · anchors: include/interfaces/IWebContributor.hpp, modules/WebServer/WebServer.hpp, template-app/src/MyApp.cpp, modules/AuthManager/AuthManager.hpp · source_doc: docs/developer/extending-the-web-portal.md · evidence: doc:docs/developer/extending-the-web-portal.md`

### [docseed-b3bffa99] *Note:* If a third variant for clickable list items is needed (e.g. WiFi scan results), use `.card--interactive` inside a `.card-grid`.
`invariant · kind: semantic · anchors: include/interfaces/IWebContributor.hpp, modules/WebServer/WebServer.hpp, template-app/src/MyApp.cpp, modules/AuthManager/AuthManager.hpp · source_doc: docs/developer/extending-the-web-portal.md · evidence: doc:docs/developer/extending-the-web-portal.md`

### [docseed-b9b89f4d] **Pass Criteria:** Second request returns **HTTP `409`** (`"OTA update already in progress"`); the primary transfer completes uninterrupted.
`invariant · kind: semantic · anchors: include/types/BootMode.hpp, modules/WebServer/WebServer.cpp, lib/ConfigManifest/ConfigManifest.hpp, include/BUILD_VERSION.h · source_doc: docs/developer/ota-e2e-test-plan.md · evidence: doc:docs/developer/ota-e2e-test-plan.md`

### [docseed-bc187fd3] `HTTP_POST` for triggering actions or saving configurations.
`contract · kind: semantic · anchors: include/interfaces/IWebContributor.hpp, modules/WebServer/WebServer.hpp, template-app/src/MyApp.cpp, modules/AuthManager/AuthManager.hpp · source_doc: docs/developer/extending-the-web-portal.md · evidence: doc:docs/developer/extending-the-web-portal.md`

### [docseed-bdf18b0b] **`.compact-row`** — Interactive input and button pair (label + input left, button right).
`invariant · kind: semantic · anchors: include/interfaces/IWebContributor.hpp, modules/WebServer/WebServer.hpp, template-app/src/MyApp.cpp, modules/AuthManager/AuthManager.hpp · source_doc: docs/developer/extending-the-web-portal.md · evidence: doc:docs/developer/extending-the-web-portal.md`

### [docseed-bfff5cab] **Hardened Web Administration**: High-performance PROGMEM Single Page Application (SPA) served by `PsychicHttpServer`, backed by **`AuthManager`** for robust portal authentication, secure session cookies, JWT bearer tokens, and captive portal provisioning.
`invariant · kind: semantic · anchors: modules/WebServer/WebServer.hpp, modules/AuthManager/AuthManager.hpp · source_doc: docs/design_specification.md · evidence: doc:docs/design_specification.md`

### [docseed-c45753c5] **A11y:** Container MUST include `role="log"` and `aria-live="polite"` for live log updates. Managed automatically by `window.renderTerminalLog()`.
`invariant · kind: semantic · anchors: include/interfaces/IWebContributor.hpp, modules/WebServer/WebServer.hpp, template-app/src/MyApp.cpp, modules/AuthManager/AuthManager.hpp · source_doc: docs/developer/extending-the-web-portal.md · evidence: doc:docs/developer/extending-the-web-portal.md`

### [docseed-c4afe042] **`window.apiFetch(url, options)`** — Serialised fetch wrapper. **Always use this instead of raw `fetch()`** — it queues requests to protect ESP32 socket pools.
`invariant · kind: semantic · anchors: include/interfaces/IWebContributor.hpp, modules/WebServer/WebServer.hpp, template-app/src/MyApp.cpp, modules/AuthManager/AuthManager.hpp · source_doc: docs/developer/extending-the-web-portal.md · evidence: doc:docs/developer/extending-the-web-portal.md`

### [docseed-c4e36311] Periodic `Upload: <N> KB written to flash` + throttled `ota.progress` events with zero EventBus drops or heap exhaustion.
`invariant · kind: semantic · anchors: include/types/BootMode.hpp, modules/WebServer/WebServer.cpp, lib/ConfigManifest/ConfigManifest.hpp, include/BUILD_VERSION.h · source_doc: docs/developer/ota-e2e-test-plan.md · evidence: doc:docs/developer/ota-e2e-test-plan.md`

### [docseed-c8b6bc51] **`window.apiFetch.enqueueTask(taskFn, delayMs)`** — Enqueue a background task in the low-priority lane, preventing it from blocking UI API requests.
`invariant · kind: semantic · anchors: include/interfaces/IWebContributor.hpp, modules/WebServer/WebServer.hpp, template-app/src/MyApp.cpp, modules/AuthManager/AuthManager.hpp · source_doc: docs/developer/extending-the-web-portal.md · evidence: doc:docs/developer/extending-the-web-portal.md`

### [docseed-cbabcb93] **A11y:** Use `<aside>` or add `role="note"` when containing supplementary guidance.
`invariant · kind: semantic · anchors: include/interfaces/IWebContributor.hpp, modules/WebServer/WebServer.hpp, template-app/src/MyApp.cpp, modules/AuthManager/AuthManager.hpp · source_doc: docs/developer/extending-the-web-portal.md · evidence: doc:docs/developer/extending-the-web-portal.md`

### [docseed-cbe0258b] Route handlers take `(PsychicRequest*, PsychicResponse*)` — use `response->send()` to reply.
`invariant · kind: semantic · anchors: include/interfaces/IWebContributor.hpp, modules/WebServer/WebServer.hpp, template-app/src/MyApp.hpp, platformio.ini, template-app · source_doc: docs/developer/sample-app-walkthrough.md · evidence: doc:docs/developer/sample-app-walkthrough.md`

### [docseed-ce338787] **Cooperative yield on CPU 0:** `modules/WebServer/WebServer.cpp` calls `yieldAfterHttpResponse()` — which invokes `vTaskDelay(1)` (1 ms at `CONFIG_FREERTOS_HZ=1000`, guarded by `#ifdef ESP_PLATFORM`) — after serving static gzip assets via `serveGzipAssetWithYield()` (built-in portal JS/CSS and consumer branding assets) and after releasing `activeHighMemRequests` on `/` and `/api/system`. T...
`invariant · kind: semantic · anchors: modules/WebServer/WebServer.cpp · source_doc: docs/developer/performance-guide.md · evidence: doc:docs/developer/performance-guide.md`

### [docseed-d0e1dff0] **SPI Flash Cache Rules During OTA** External PSRAM is inaccessible while the SPI flash cache is disabled during flash write operations. Any access to PSRAM during an OTA write causes a fatal CPU cache fault.
`invariant · kind: semantic · anchors: modules/WebServer/WebServer.hpp · source_doc: docs/developer/performance-guide.md · evidence: doc:docs/developer/performance-guide.md`

### [docseed-d4c5a19a] `GET /api/system` reports **`ota_running_partition == "app1"`** and **`firmware_version == "<Version B>"`**.
`invariant · kind: semantic · anchors: include/types/BootMode.hpp, modules/WebServer/WebServer.cpp, lib/ConfigManifest/ConfigManifest.hpp, include/BUILD_VERSION.h · source_doc: docs/developer/ota-e2e-test-plan.md · evidence: doc:docs/developer/ota-e2e-test-plan.md`

### [docseed-d4dd93bf] **`getMaxPostBody()`**: Overrides the maximum allowed request body size (default: 4096 bytes, ADR-15).
`invariant · kind: semantic · anchors: include/interfaces/IWebContributor.hpp, modules/WebServer/WebServer.hpp · source_doc: docs/design_specification.md · evidence: doc:docs/design_specification.md`

### [docseed-d5489a1d] **Path Naming:** All API paths must start with `/api/` followed by your module's namespace: `/api/<namespace>/<endpoint>`.
`contract · kind: semantic · anchors: include/interfaces/IWebContributor.hpp, modules/WebServer/WebServer.hpp, template-app/src/MyApp.cpp, modules/AuthManager/AuthManager.hpp · source_doc: docs/developer/extending-the-web-portal.md · evidence: doc:docs/developer/extending-the-web-portal.md`

### [docseed-d9944958] **`window.renderTerminalLog(containerId)`** — Initialize a terminal log viewer inside a container element (`role="log"`, `aria-live="polite"`). Returns `{ append(line), clear(), scrollToBottom() }`.
`invariant · kind: semantic · anchors: include/interfaces/IWebContributor.hpp, modules/WebServer/WebServer.hpp, template-app/src/MyApp.cpp, modules/AuthManager/AuthManager.hpp · source_doc: docs/developer/extending-the-web-portal.md · evidence: doc:docs/developer/extending-the-web-portal.md`

### [docseed-e4678712] `BOARD_HTTPS_MAX_OPEN_SOCKETS`: `2` fallback (`esp32dev`), `4` on PSRAM S3 boards (`esp32s3nano`, `crowpanel-128-rotary`)
`contract · kind: semantic · anchors: modules/WebServer/WebServer.hpp · source_doc: docs/developer/extending-the-web-portal.md · evidence: doc:docs/developer/extending-the-web-portal.md`

### [docseed-e59ace88] `prepareUpload` returns **HTTP `202`** (`{"status":"rebooting_for_upload","timeoutSec":120}`).
`invariant · kind: semantic · anchors: include/types/BootMode.hpp, modules/WebServer/WebServer.cpp, lib/ConfigManifest/ConfigManifest.hpp, include/BUILD_VERSION.h · source_doc: docs/developer/ota-e2e-test-plan.md · evidence: doc:docs/developer/ota-e2e-test-plan.md`

### [docseed-e6273f65] `GET /api/weather/status` — returns all current weather data
`invariant · kind: semantic · anchors: include/interfaces/IWebContributor.hpp, modules/WebServer/WebServer.hpp · source_doc: docs/developer/sample-app-walkthrough.md · evidence: doc:docs/developer/sample-app-walkthrough.md`

### [docseed-e8ab2436] Streams the entire firmware binary without HTTP `413`, then returns **HTTP `403`** (`"Signature verification failed — firmware rejected"`).
`invariant · kind: semantic · anchors: include/types/BootMode.hpp, modules/WebServer/WebServer.cpp, lib/ConfigManifest/ConfigManifest.hpp, include/BUILD_VERSION.h · source_doc: docs/developer/ota-e2e-test-plan.md · evidence: doc:docs/developer/ota-e2e-test-plan.md`

### [docseed-ea3ae43f] `GET /api/weather/config` — returns config + API key status
`invariant · kind: semantic · anchors: include/interfaces/IWebContributor.hpp, modules/WebServer/WebServer.hpp · source_doc: docs/developer/sample-app-walkthrough.md · evidence: doc:docs/developer/sample-app-walkthrough.md`

### [docseed-f5e5b235] **Retiring Legacy Overrides**: Manual manipulation of `getServer().config.stack_size` or `max_open_sockets` is **retired** (and never propagated to `PsychicHttpsServer::ssl_config.httpd`). Use `setHttpConfig()`, `setHttpsMaxOpenSockets()`, or `board.h` macros instead. **Flash Safety Rule**: The HTTP task stack MUST remain in internal DRAM (`MALLOC_CAP_INTERNAL`). Do not place the HTTP server ta...
`invariant · kind: semantic · anchors: modules/WebServer/WebServer.hpp · source_doc: docs/developer/extending-the-web-portal.md · evidence: doc:docs/developer/extending-the-web-portal.md`

### [docseed-fb2a2d82] **A11y:** Set `aria-busy="true"` dynamically during async operations to announce loading state to screen readers.
`invariant · kind: semantic · anchors: include/interfaces/IWebContributor.hpp, modules/WebServer/WebServer.hpp, template-app/src/MyApp.cpp, modules/AuthManager/AuthManager.hpp · source_doc: docs/developer/extending-the-web-portal.md · evidence: doc:docs/developer/extending-the-web-portal.md`

### [docseed-fb6ce576] **Watchdog integrity:** `CONFIG_ESP_TASK_WDT_CHECK_IDLE_TASK_CPU0=y` and `CONFIG_ESP_TASK_WDT_CHECK_IDLE_TASK_CPU1=y` remain enabled; the Task Watchdog is never disabled or lengthened to mask stalls.
`invariant · kind: semantic · anchors: modules/WebServer/WebServer.hpp, hardware/_common/board_contract.h · source_doc: docs/developer/performance-guide.md · evidence: doc:docs/developer/performance-guide.md`

### [docseed-fd808463] **HTTP/MCP Authentication Middleware:** `WebServer.cpp:508-540` guards all `/api/*` routes via `AuthManager::checkPortalAuth()` (`AuthManager.cpp:138-156`) except a minimal public whitelist (`/api/auth/status`, `/api/auth/login`, `/api/auth/password`, exact `path == "/api/system"` so `/api/system/restart` and `/api/system/factory-reset` stay protected, `/api/tabs`, `/api/app`, and `/api/mcp`)....
`invariant · kind: semantic · anchors: modules/WebServer/WebServer.hpp, modules/AuthManager/AuthManager.hpp · source_doc: docs/release-audits/v1.0.0-beta.1.md · evidence: doc:docs/release-audits/v1.0.0-beta.1.md`

## Ruled out, failure signatures and gotchas

### [docseed-54ca5563] If you omit the IIFE wrapper, any `const`, `let`, or `function` declarations at the top level will collide with identically-named symbols from other tabs, causing hard-to-debug runtime errors.
`failure-signature · kind: procedural · anchors: include/interfaces/IWebContributor.hpp, modules/WebServer/WebServer.hpp, template-app/src/MyApp.cpp, modules/AuthManager/AuthManager.hpp · source_doc: docs/developer/extending-the-web-portal.md · evidence: doc:docs/developer/extending-the-web-portal.md`

### [docseed-a5bfe894] **Alerts:** Use the `.alert` component for inline feedback (e.g., `<div class="alert alert--info" role="status">Message</div>`). Modifiers include `--success`, `--error`, `--warning`, and `--info`.
`failure-signature · kind: procedural · anchors: include/interfaces/IWebContributor.hpp, modules/WebServer/WebServer.hpp, template-app/src/MyApp.cpp, modules/AuthManager/AuthManager.hpp · source_doc: docs/developer/extending-the-web-portal.md · evidence: doc:docs/developer/extending-the-web-portal.md`

### [docseed-c9dfa8f7] **`window.showToast(message, type, duration)`** — Slide-in toast notification. Types: `'success'`, `'error'`, `'warning'`, `'info'`.
`failure-signature · kind: procedural · anchors: include/interfaces/IWebContributor.hpp, modules/WebServer/WebServer.hpp, template-app/src/MyApp.cpp, modules/AuthManager/AuthManager.hpp · source_doc: docs/developer/extending-the-web-portal.md · evidence: doc:docs/developer/extending-the-web-portal.md`

### [docseed-f4cc1460] `POST /api/ota {"action":"status"}` reports `state: "error"`, `lastBootOutcome: "failed"`, `lastBootError`, and `lastError` (preserved across `checkOnBoot` and daily auto-checks until cleared by an explicit user action or successful OTA); BLE returns to `Active` / advertising.
`failure-signature · kind: procedural · anchors: include/types/BootMode.hpp, modules/WebServer/WebServer.cpp, lib/ConfigManifest/ConfigManifest.hpp, include/BUILD_VERSION.h · source_doc: docs/developer/ota-e2e-test-plan.md · evidence: doc:docs/developer/ota-e2e-test-plan.md`

## Procedures / Recipes

### [docseed-0daee0bc] 1B — Enter `UploadWindow` & Negative Checks (Missing / Corrupted Signature): `curl -i -X POST http://$DEVICE_IP/api/ota -H 'Content-Type: application/json' -d '{"action":"prepareUpload"}'`
`recipe · kind: procedural · anchors: include/types/BootMode.hpp, modules/WebServer/WebServer.cpp, lib/ConfigManifest/ConfigManifest.hpp, include/BUILD_VERSION.h · source_doc: docs/developer/ota-e2e-test-plan.md · evidence: doc:docs/developer/ota-e2e-test-plan.md`

### [docseed-10354c24] 1A — Normal-Boot Upload Gate (`HTTP 409`): `curl -i -F "signature=@firmware-B.bin.sig" -F "firmware=@firmware-B.bin" http://$DEVICE_IP/api/ota/upload`
`recipe · kind: procedural · anchors: include/types/BootMode.hpp, modules/WebServer/WebServer.cpp, lib/ConfigManifest/ConfigManifest.hpp, include/BUILD_VERSION.h · source_doc: docs/developer/ota-e2e-test-plan.md · evidence: doc:docs/developer/ota-e2e-test-plan.md`

### [docseed-14f462a1] While a non-streaming OTA operation (for example, a pull-OTA or `checkOnBoot` in `Checking` / `Downloading`) is in progress, fire a second request from another terminal: (`curl -i -X POST http://$DEVICE_IP/api/ota -H 'Content-Type: application/json' -d '{"action":"install"}'`)
`recipe · kind: procedural · anchors: include/types/BootMode.hpp, modules/WebServer/WebServer.cpp, lib/ConfigManifest/ConfigManifest.hpp, include/BUILD_VERSION.h · source_doc: docs/developer/ota-e2e-test-plan.md · evidence: doc:docs/developer/ota-e2e-test-plan.md`

### [docseed-acfb9f11] In ArduinoJson v7, `StaticJsonDocument` and `DynamicJsonDocument` are removed — use `JsonDocument` instead. Keep POST bodies within the 4096-byte cap enforced by PsychicHttp to bound memory usage under concurrent load.
`recipe · kind: procedural · anchors: include/interfaces/IWebContributor.hpp, modules/WebServer/WebServer.hpp, template-app/src/MyApp.cpp, modules/AuthManager/AuthManager.hpp · source_doc: docs/developer/extending-the-web-portal.md · evidence: doc:docs/developer/extending-the-web-portal.md`

### [docseed-fdb5bfd2] 1C — Positive: `prepareUpload` → Valid Signed Upload (`app0` → `app1`) & Web Portal Flow: `curl -i -X POST http://$DEVICE_IP/api/ota -H 'Content-Type: application/json' -d '{"action":"prepareUpload"}'`
`recipe · kind: procedural · anchors: include/types/BootMode.hpp, modules/WebServer/WebServer.cpp, lib/ConfigManifest/ConfigManifest.hpp, include/BUILD_VERSION.h · source_doc: docs/developer/ota-e2e-test-plan.md · evidence: doc:docs/developer/ota-e2e-test-plan.md`
