# Performance Guide

> ESP32 App Foundation (c) 2026 CB Labs
>
> Hardware constraints, RAM budgeting, TLS memory management, PSRAM utilisation, flash partitioning, and profiling techniques for ESP32 applications.

---

This guide explains how to measure and optimise performance in the ESP32 App Foundation. Embedded systems have fixed resources — understanding where every kilobyte goes is the difference between a device that runs for years and one that crashes overnight.

**Prerequisites:** Read the [Architecture Overview](architecture-overview.md) and [Coding Patterns](coding-patterns.md) first.

---

## 1. ESP32 Hardware Overview

The framework supports multiple ESP32 variants. Understanding their capabilities determines your memory strategy, partition scheme, and feature set.

### Comparison Table

| Feature | ESP32 (Classic) | ESP32-S3 |
| :--- | :--- | :--- |
| **CPU** | Dual-core Xtensa LX6, 240 MHz | Dual-core Xtensa LX7, 240 MHz |
| **Internal SRAM** | ~520 KB total (~320 KB usable after boot) | ~512 KB total (~400 KB usable after boot) |
| **PSRAM** | Typically none (external chips possible) | Often 2 MB or 8 MB (Octal SPI) |
| **Typical Flash** | 4 MB | 8 MB – 16 MB |
| **WiFi** | 802.11 b/g/n | 802.11 b/g/n |
| **Bluetooth** | BT 4.2 + BLE | BT 5.0 + BLE |
| **USB** | None (UART bridge) | Native USB (OTG) |

### Typical Free Heap After Framework Boot

After the framework completes its `begin()` phase (WiFi connected, config loaded, web server started, all modules registered), expect:

| Variant | Free Internal Heap | Largest Free Block |
| :--- | :--- | :--- |
| ESP32 Classic (no PSRAM) | ~80 KB – 120 KB | ~60 KB – 80 KB |
| ESP32-S3 (with 8 MB PSRAM) | ~150 KB – 200 KB internal | ~100 KB+ internal |

> [!IMPORTANT]
> These numbers vary significantly based on which modules are registered, how many web routes exist, and whether TLS connections are active. Always measure your specific configuration.

---

## 2. RAM Budgeting

Memory is the single most constrained resource on the ESP32. Every module, every connection, and every buffer competes for the same finite pool of internal SRAM.

### Budgeting Targets

| Threshold | Value | Meaning |
| :--- | :--- | :--- |
| **Runtime Target** | > 150 KB free | Healthy module-loaded application at idle |
| **Absolute Minimum** | ≥ 50 KB free | Below this, TLS handshakes may fail |
| **Critical** | < 30 KB free | System instability, potential OOM crashes |

### Where Memory Goes

Understanding the major consumers helps you plan capacity:

| Consumer | Approximate Cost | Notes |
| :--- | :--- | :--- |
| WiFi stack | ~40 KB | Reserved by ESP-IDF during `WiFi.begin()` |
| TLS connection (active) | ~20 – 30 KB | Per connection, idle state |
| TLS handshake (peak) | ~40 – 50 KB | Transient during connection setup |
| ArduinoJson document | 1 – 16 KB | Depends on document size |
| Display buffer (U8G2, 128×64) | ~1 KB | Per full-screen buffer |
| Web server (PsychicHttp) | ~5 – 10 KB | Connection pool and handlers |
| EventBus subscriptions | ~0.5 KB | Static function pointers, minimal overhead |

### Static vs Dynamic Allocation

Favour static allocation wherever possible. Static memory is reserved at compile time, making `.bss` and `.data` sizes visible in build logs. Dynamic allocation (`new`, `malloc`) hides memory consumption until runtime, when it's harder to diagnose.

```cpp
// ✅ Static allocation — visible in build logs
class MyModule : public ITickable {
    char _buffer[256];            // Compile-time reservation
    JsonDocument _doc;                // ArduinoJson v7 unified type
};

// ❌ Dynamic allocation — hidden until runtime
class MyModule : public ITickable {
    char* _buffer = nullptr;
    void begin() {
        _buffer = new char[256]; // Invisible to the linker
    }
};
```

---

## 3. Heap Management

### The Two-Tier Vector Model

The framework prevents continuous reallocation and fragmentation as module vectors grow during boot:

1. **Initial Reserve:** The framework reserves capacity upfront for the anticipated number of modules.
2. **Compact and Lock:** At the end of `Application::begin()`, the framework calls `shrink_to_fit()` on all major module vectors and locks them, converting them to a read-only list for the duration of runtime.

This guarantees that vectors use the exact amount of memory needed, returning unused reserved capacity to the heap.

```mermaid
flowchart LR
    A["Boot Phase<br>Vectors grow<br>as modules register"] --> B["begin() completes<br>shrink_to_fit() called<br>Vectors locked"]
    B --> C["Runtime<br>No vector reallocation<br>Stable heap"]
```

### Monitoring the Heap

The framework publishes real-time heap telemetry via the EventBus:

- **Topic:** `system.heap`
- **Payload:** `SystemHeapPayload` containing `free_heap_bytes` and `minimum_free_heap_bytes`

To manually query heap state at any point in your code:

```cpp
#include <esp_heap_caps.h>

void logHeapStatus(const char* label) {
    size_t free_heap = heap_caps_get_free_size(MALLOC_CAP_INTERNAL);
    size_t largest_block = heap_caps_get_largest_free_block(MALLOC_CAP_INTERNAL);
    ESP_LOGI(TAG, "[%s] Free heap: %u bytes, Largest block: %u bytes",
             label, static_cast<unsigned>(free_heap), static_cast<unsigned>(largest_block));
}
```

> [!WARNING]
> **`heap_caps_get_free_size()` ≠ allocatable memory.** Total free heap can report 60 KB, but if the largest contiguous block is only 20 KB, a 30 KB TLS allocation will still fail. Always check `heap_caps_get_largest_free_block()` for TLS readiness.

### Anti-Fragmentation Rules

1. **No Heap Allocation in `tick()` Loops** — Code inside `tick()` executes dozens of times per second. `new`, `malloc`, `String` concatenation, and `std::vector::push_back()` inside `tick()` will fragment the heap within hours. Pre-allocate buffers as class members during `begin()`.

2. **Avoid Arduino `String`** — Arduino's `String` class uses hidden dynamic allocation and concatenation operations that fragment the heap quickly. Use `std::string`, `const char*`, or fixed-size `char` arrays. If `String` is unavoidable, call `reserve()` upfront.

3. **Pre-allocate Buffers** — For repeated I/O operations (serial parsing, HTTP responses), allocate the buffer once at initialisation and reuse it.

```cpp
// ✅ Pre-allocated buffer — no runtime allocation
class SensorModule : public ITickable {
    char _responseBuffer[512];  // Allocated once, reused every tick

    void tick(uint32_t now) override {
        // Use _responseBuffer for serial reads — zero allocations
    }
};
```

---

## 4. TLS Memory

TLS connections (HTTPS, MQTT over TLS) are the **single largest consumer of RAM** in ESP32 applications. A single misconfigured TLS handshake can consume all available heap and crash the device.

### The TLS Handshake Cost

| Phase | Memory Cost |
| :--- | :--- |
| **Handshake Peak** | ~40 KB – 50 KB contiguous |
| **Connection Idle** | ~20 KB – 30 KB |
| **Connection Teardown** | Memory returned to heap (but may be fragmented) |

> [!CAUTION]
> The handshake requires a **contiguous** block of memory. Even if total free heap is 60 KB, if fragmentation has reduced the largest contiguous block to 25 KB, the handshake will fail with an `mbedtls` allocation error. Use `heap_caps_get_largest_free_block(MALLOC_CAP_INTERNAL)` to check contiguous availability before initiating TLS connections.

### WiFiClientSecure Placement (ADR-14)

`WiFiClientSecure` objects are exceptionally large (often > 500 bytes for the object alone, plus internal buffers). They must **never** be placed on the stack:

```cpp
// ❌ Stack allocation — will overflow a FreeRTOS task stack
void fetchData() {
    WiFiClientSecure client;  // > 500 bytes on the stack!
    client.connect(host, 443);
}

// ✅ Heap allocation — controlled lifetime
class MyDataSource : public IDataSource {
    std::unique_ptr<WiFiClientSecure> _client;

    void begin() {
        _client = std::make_unique<WiFiClientSecure>();
    }

    UpdateStatus fetchUpdate() override {
        _client->connect(_host, 443);
        // ... fetch data ...
        return UpdateStatus::Success;
    }
};

// ✅ Member variable — lifetime tied to module
class MyDataSource : public IDataSource {
    WiFiClientSecure _client;  // Member, not local
};
```

### mbedTLS Configuration Tuning

Reduce memory pressure by optimising `sdkconfig`:

| Setting | Default | Recommended | Savings |
| :--- | :--- | :--- | :--- |
| `MBEDTLS_SSL_MAX_CONTENT_LEN` | 16384 | 4096 or 8192 | ~8 – 12 KB per connection |
| Dynamic buffer allocation | Often disabled | Enable | Allocates only what's needed |

> [!NOTE]
> Reducing `MBEDTLS_SSL_MAX_CONTENT_LEN` to 4096 requires the server to support TLS fragment sizes ≤ 4096. Most modern servers do, but verify before deploying.

### Cipher Suite Selection

Constrained devices should limit the allowed cipher suites to faster, more memory-efficient options:

| Recommended Cipher | Why |
| :--- | :--- |
| `TLS_ECDHE_ECDSA_WITH_AES_128_GCM_SHA256` | Fast ECDSA verification, 128-bit AES, low memory |
| `TLS_ECDHE_RSA_WITH_AES_128_GCM_SHA256` | RSA fallback, still efficient |

Avoid 256-bit AES or slower Diffie-Hellman suites unless your security policy explicitly requires them.

### Connection Pooling

Avoid tearing down and re-establishing TLS connections on every fetch cycle. Each handshake costs ~40-50 KB of transient heap. Instead:

1. Keep the `WiFiClientSecure` as a module member variable.
2. Reuse the connection across fetch cycles where the server supports HTTP keep-alive.
3. Only reconnect when the connection drops or the server closes it.

### TLS Memory Optimization

The framework's `sdkconfig.defaults` includes mbedTLS tuning (introduced in PR-29) that significantly reduces TLS heap consumption. These are pure `sdkconfig` changes — zero source code modifications.

#### Key sdkconfig Settings

| Setting | Effect | Savings |
| :--- | :--- | :--- |
| `CONFIG_MBEDTLS_DYNAMIC_BUFFER=y` | TX/RX buffers allocated on-demand, freed when idle | ~16–20 KB per idle connection |
| `CONFIG_MBEDTLS_SSL_KEEP_PEER_CERTIFICATE=n` | Discards peer cert after handshake verification | ~2–3 KB per connection |
| `CONFIG_MBEDTLS_CERTIFICATE_BUNDLE_DEFAULT_CMN=y` | Includes the most common CAs (~99% of public servers; framework default in `sdkconfig.defaults:234-235`) | ~16 KB flash (vs ~62 KB for `DEFAULT_FULL`) |
| `CONFIG_MBEDTLS_SSL_RENEGOTIATION=n` | Disables TLS renegotiation (security anti-pattern) | Code size reduction |
| `CONFIG_MBEDTLS_CLIENT_SSL_SESSION_TICKETS=n` | Disables session tickets (marginal benefit for short-lived connections) | Code size reduction |

> [!IMPORTANT]
> The 16 KB RX buffer (`CONFIG_MBEDTLS_SSL_IN_CONTENT_LEN=16384`) **cannot be reduced**. CDNs (Fastly, Cloudflare) send full-size TLS records. A smaller buffer causes `MBEDTLS_ERR_SSL_BUFFER_TOO_SMALL` failures.

#### Measured Results (ESP32-S3 NanoS3)

| Metric | Before Optimization | After Optimization | Delta |
| :--- | :--- | :--- | :--- |
| Idle free heap | 148,683 B | 167,495 B | **+18,812 (+12.7%)** |
| Minimum free heap | 86,063 B | 140,035 B | **+53,972 (+62.7%)** |
| Largest free block | 71,680 B | 90,112 B | **+18,432 (+25.7%)** |

After a full CA-validated TLS handshake + GitHub API call, `heap_min_free` never dropped below **124 KB** (vs 86 KB pre-optimization).

#### Certificate Bundle Modes

The framework enables `CONFIG_MBEDTLS_CERTIFICATE_BUNDLE=y` with `CONFIG_MBEDTLS_CERTIFICATE_BUNDLE_DEFAULT_CMN=y` by default (`sdkconfig.defaults:234-235`), providing broad TLS coverage (~99% of public servers) at ~16 KB flash cost. OTA manifest and signature fetches pin root CAs in `lib/OTACerts/OTACerts.h` via `setCACert(OTA_CA_BUNDLE)` (falling back to `useDefaultCertBundle()` on TLS certificate errors), while OTA firmware downloads and `DataManager` external HTTPS calls use `FrameworkSecureClient::useDefaultCertBundle()` (the ESP-IDF root CA bundle). Boards that need different coverage can override the mode in their board-specific `sdkconfig.defaults`:

| Mode | CAs Included | Flash Cost |
| :--- | :--- | :--- |
| `DEFAULT_CMN` | Most common CAs (~99% of public servers; framework default) | ~16 KB |
| `DEFAULT_FULL` | All Mozilla CAs (maximum compatibility) | ~62 KB |
| `CONFIG_MBEDTLS_CERTIFICATE_BUNDLE=n` | None — manual CA pinning only | Saves ~16 KB |

Override in your board-specific `sdkconfig.defaults`:

```ini
# Example: upgrade to the full Mozilla CA bundle (avoid on esp32dev)
CONFIG_MBEDTLS_CERTIFICATE_BUNDLE_DEFAULT_CMN=n
CONFIG_MBEDTLS_CERTIFICATE_BUNDLE_DEFAULT_FULL=y

# Or disable the bundle completely (only if nothing calls esp_crt_bundle_attach())
# CONFIG_MBEDTLS_CERTIFICATE_BUNDLE=n
```

> [!WARNING]
> Do **NOT** set `CONFIG_MBEDTLS_CERTIFICATE_BUNDLE_DEFAULT_NONE=y`. As documented in `sdkconfig.defaults:232-233`, it triggers an ESP-IDF CMake bug that prevents **all** managed component `.S` assembly files from being generated. Setting `CONFIG_MBEDTLS_CERTIFICATE_BUNDLE=n` saves ~16 KB only if manual CA pinning is used everywhere and nothing calls `esp_crt_bundle_attach()` (otherwise linking fails).

---

## 5. HTTP Server Stack & Deep-Stack DRAM Optimization

The web server (`WebServerManager`) manages HTTP (port 80) and HTTPS (port 443) traffic. Optimizing its memory footprint is critical for preserving internal DRAM for lwIP network pbufs.

### Correct Concurrency & Memory Model

PsychicHttp compiles **without** `ENABLE_ASYNC` defined:
- **No Async Worker Pool**: There is no pool of 8 async workers (no 32 KB pool overhead).
- **Single HTTP Task**: Exactly **one** httpd server task runs all HTTP handlers synchronously.
- **Max Open Sockets**: Default is **7** (`HTTPD_DEFAULT_CONFIG`), not 9.
- **Footprint**: The total static HTTP infrastructure footprint is ~8–10 KB (task stack + socket control structures).

### Sizing the HTTP Task Stack

Historically, the HTTP server task stack was configured to 16 KB to accommodate PNG screenshot generation (`tdefl` compression). Sizing the shared httpd task for this single worst-case route consumed 16 KB of internal DRAM on every board, causing lwIP pbuf starvation on DRAM-constrained targets.

By offloading PNG compression to the `DeepStackExecutor` service, the HTTP server task stack is reduced from 16 KB to **8 KB** (`BOARD_HTTP_STACK_SIZE`), returning **8 KB of internal DRAM** to the system.

### DeepStackExecutor Offloading

`DeepStackExecutor` ([lib/DeepStackExecutor/DeepStackExecutor.h](../../lib/DeepStackExecutor/DeepStackExecutor.h)) executes heavy callables on a persistent worker task with a PSRAM-backed static stack created via `xTaskCreateWithCaps(MALLOC_CAP_SPIRAM)`. During `BootMode::OtaMaintenance`, `DisplayServiceHelper` skips starting the `DeepStackExecutor` worker so display status screens remain active without spawning background PSRAM screenshot tasks.

### Screenshot Capability Matrix

| Board Capability | Screenshot Path | httpd Stack Size | Internal DRAM Savings |
|---|---|---|---|
| PSRAM + `CONFIG_SPIRAM_ALLOW_STACK_EXTERNAL_MEMORY=y` | Real-time `tdefl` on PSRAM worker (`DeepStackExecutor`) | 8 KB (`BOARD_HTTP_STACK_SIZE`) | **−8 KB** internal DRAM |
| No PSRAM / Stacks disabled | Stored-PNG shallow fallback path | 8 KB (`BOARD_HTTP_STACK_SIZE`) | **−8 KB** internal DRAM |

### OTA Flash-Safety & Maintenance-Boot DRAM Isolation

> [!CAUTION]
> **SPI Flash Cache Rules During OTA**
> External PSRAM is inaccessible while the SPI flash cache is disabled during flash write operations. Any access to PSRAM during an OTA write causes a fatal CPU cache fault.

1. **Dedicated OTA Maintenance Boot (`BootMode::OtaMaintenance`) Replaces Runtime `FullTeardown` (`#341`):** Firmware updates never execute alongside an active BLE stack or long-uptime fragmented heap. Both GitHub Pull-OTA and Manual Signed Upload reboot into `BootMode::OtaMaintenance` via `OtaBootState` (`RTC_NOINIT_ATTR`). Inside Arduino's `initArduino()` *before* `setup()`, `extern "C" bool bleInUse(void)` returns `!OtaBootState::latchEarly().isOtaMaintenance()` (`false`), releasing ~35–40 KB of BT controller ROM data/BSS directly into the fresh boot heap without runtime `esp_bt_mem_release()` or NimBLE teardown. Skipping `BLEManager`, `DataManager`, and consumer modules saves another ~30–35 KB, yielding ~70–75 KB of contiguous internal DRAM for TLS and flash writes (see [ADR: Unified Dedicated OTA Maintenance Boot](adr/adr-ota-maintenance-boot.md)).
2. **HTTP Task Stack Must Remain Internal DRAM**: Never place the `httpd` task stack in PSRAM (`task_caps` must remain `MALLOC_CAP_INTERNAL`), because direct-upload OTA (`Update.write`) and LittleFS config saves execute directly on the `httpd` task thread.
3. **All Flash-Writing Task Stacks Must Remain Internal DRAM**: Alongside `httpd`, the `ota_worker` task (`OTA_TASK_STACK_BYTES = 16384`), `DataManager` worker task (`DEFAULT_WORKER_STACK_SIZE = 12288`), `Audit` worker task (`AuditModule`), and `loopTask` (`CONFIG_ESP_MAIN_TASK_STACK_SIZE`) MUST allocate their stacks in internal DRAM (`MALLOC_CAP_INTERNAL`).
4. **NimBLE Must Remain Internal DRAM (`BootMode::Normal`)**: `hardware/_common/sdkconfig.ble.defaults` enforces `CONFIG_BT_NIMBLE_MEM_ALLOC_MODE_INTERNAL=y` so controller DMA and `s32c1i` atomics never touch PSRAM during normal operation.
5. **Mutual-Exclusion Gate**: `DisplayServiceHelper` checks `OTAUpdateManager::getState() != Idle` and returns HTTP 503 if an OTA update is active (and skips `DeepStackExecutor` entirely in `BootMode::OtaMaintenance`).

### HTTP Task Affinity, Priority & Cooperative Yielding (#358)

ESP-IDF's `HTTPD_DEFAULT_CONFIG()` defaults to `core_id = tskNO_AFFINITY` and `task_priority = tskIDLE_PRIORITY + 5` (`5`). On dual-core no-PSRAM boards such as `esp32dev` (`CONFIG_ARDUINO_RUNNING_CORE=1`), concurrent HTTP bursts can preempt `loopTask` (CPU 1, priority `1`) and starve `IDLE1` (priority `0`) past the 5 s Task Watchdog timeout.

To keep both cores responsive, `hardware/_common/board_contract.h` defines two board-overridable tuning knobs (mirrored as `#ifndef` fallbacks in `modules/WebServer/WebServer.hpp`):

| Macro | Default | Rationale |
| :--- | :--- | :--- |
| `BOARD_HTTP_TASK_CORE` | `0` (dual-core) / `(-1)` (`CONFIG_FREERTOS_UNICORE`) | Pins `httpd` to CPU 0 on dual-core targets so `loopTask` (CPU 1) and `IDLE1` remain unstarved. The `(-1)` sentinel on unicore builds maps to `tskNO_AFFINITY` in `WebServer.cpp` (keeping `board_contract.h` free of FreeRTOS headers). |
| `BOARD_HTTP_TASK_PRIORITY` | `2` (`tskIDLE_PRIORITY + 2`) | Lowered from ESP-IDF's default `5` so HTTP remains responsive above `loopTask` (`1`) and `IDLE` (`0`) without preempting `DataManager`, `ota_worker`, or `ble_worker` (`5`). |

- **HTTPS parity:** `WebServerManager::begin()` applies both `core_id` and `task_priority` to `_httpServer.config`, `_httpsServer->config`, and `_httpsServer->ssl_config.httpd` (because `PsychicHttpsServer` does not copy all fields from `config` into `ssl_config.httpd`).
- **Cooperative yield on CPU 0:** `modules/WebServer/WebServer.cpp` calls `yieldAfterHttpResponse()` — which invokes `vTaskDelay(1)` (1 ms at `CONFIG_FREERTOS_HZ=1000`, guarded by `#ifdef ESP_PLATFORM`) — after serving static gzip assets via `serveGzipAssetWithYield()` (built-in portal JS/CSS and consumer branding assets) and after releasing `activeHighMemRequests` on `/` and `/api/system`. This prevents pinning `httpd` to CPU 0 from shifting starvation to `IDLE0`. Note that `taskYIELD()` cannot be used here because it only switches to equal-or-higher priority tasks and would never schedule `IDLE0`.
- **Watchdog integrity:** `CONFIG_ESP_TASK_WDT_CHECK_IDLE_TASK_CPU0=y` and `CONFIG_ESP_TASK_WDT_CHECK_IDLE_TASK_CPU1=y` remain enabled; the Task Watchdog is never disabled or lengthened to mask stalls.

---

## 6. PSRAM

Pseudo-Static RAM (PSRAM) extends the ESP32's available memory but comes with critical performance and safety caveats.

### Hardware Availability

| Variant | PSRAM | Interface |
| :--- | :--- | :--- |
| ESP32 (Classic) | Typically none | External chips require specific pin configs |
| ESP32-S3 | Often 2 MB or 8 MB | Octal SPI (OPI), high throughput |

### Detection and Allocation

To explicitly allocate memory in PSRAM:

```cpp
#include <esp_heap_caps.h>

// Allocate a large buffer in PSRAM
void* buffer = heap_caps_malloc(size, MALLOC_CAP_SPIRAM);
if (buffer == nullptr) {
    ESP_LOGE(TAG, "PSRAM allocation failed — PSRAM may not be available");
    // Fall back to internal RAM or reduce buffer size
}
```

> [!IMPORTANT]
> If PSRAM is unavailable, `heap_caps_malloc(size, MALLOC_CAP_SPIRAM)` returns `nullptr`. Always check the return value.

### When to Use PSRAM

| Use Case | PSRAM? | Reason |
| :--- | :--- | :--- |
| Large display buffers (TFT, e-ink) | ✅ Yes | Too large for internal RAM |
| Large JSON parsing payloads | ✅ Yes | Avoids fragmenting internal heap |
| Audio buffers | ✅ Yes | Typically > 8 KB |
| ISR context variables | ❌ Never | PSRAM inaccessible during cache-disabling operations (e.g., flash writes) |
| High-frequency data access (DSP loops) | ❌ Avoid | SPI latency causes timing jitter |
| `ITickable` core logic with deterministic timing | ❌ Avoid | SPI access latency is unpredictable |

### Stack in PSRAM

For large FreeRTOS tasks that don't fit in internal RAM, the task stack can be placed in PSRAM:

```cpp
// Place a large task stack in PSRAM (ESP32-S3 only)
xTaskCreateStatic(
    taskFunction,
    "BigTask",
    32768,           // 32 KB stack — too large for internal RAM
    nullptr,
    1,
    psramStackBuffer, // Buffer allocated via heap_caps_malloc(MALLOC_CAP_SPIRAM)
    &taskControlBlock
);
```

> [!WARNING]
> A stack in PSRAM is significantly slower. Function calls and local variable access have higher latency due to SPI bus overhead. Profile your task performance after moving to PSRAM.

### Speed Tradeoffs

| Memory Type | Access Speed | Latency |
| :--- | :--- | :--- |
| Internal SRAM | ~1 cycle | Deterministic |
| PSRAM (Octal SPI, 80 MHz) | High throughput | Higher latency, bus contention |
| PSRAM (Quad SPI, 40 MHz) | Moderate throughput | Significantly higher latency |

### ESP32-S3 PSRAM TLS & lwIP Offload (#321)

On ESP32-S3 boards with Octal PSRAM (`hardware/esp32s3nano/sdkconfig.defaults` and `hardware/crowpanel-128-rotary/sdkconfig.defaults`), the framework offloads large networking and TLS dynamic buffers to PSRAM to preserve internal DRAM headroom for OTA and BLE:

| Setting | Effect | Safety Constraint |
| :--- | :--- | :--- |
| `CONFIG_SPIRAM_TRY_ALLOCATE_WIFI_LWIP=y` | Allocates WiFi/lwIP TX/RX buffers in PSRAM first (internal DRAM fallback) | Safe — WiFi/lwIP drivers handle cache boundaries |
| `CONFIG_MBEDTLS_EXTERNAL_MEM_ALLOC=y` | Routes mbedTLS session and handshake dynamic buffers to PSRAM | Safe — TLS buffers are not touched inside SPI flash critical sections |
| `CONFIG_BT_NIMBLE_MEM_ALLOC_MODE_INTERNAL=y` | Keeps all NimBLE host/controller allocations in internal DRAM (`sdkconfig.ble.defaults`) | Required — BLE controller DMA and Xtensa `s32c1i` atomics cannot use PSRAM |

> [!CAUTION]
> **Keep Flash-Writing Task Stacks in Internal DRAM:** Enabling `CONFIG_SPIRAM_TRY_ALLOCATE_WIFI_LWIP=y` and `CONFIG_MBEDTLS_EXTERNAL_MEM_ALLOC=y` must never be combined with moving `httpd`, `ota_worker`, `DataManager`, `Audit`, or `loopTask` stacks into PSRAM. Any task that performs `LittleFS` or `esp_ota_write` calls while its stack resides in PSRAM will trigger a fatal SPI XIP-cache fault.

`Application::_reportHeap()` logs both internal DRAM (`dram_free`, `dram_max_block` via `MALLOC_CAP_INTERNAL`) and PSRAM (`psram_free` via `MALLOC_CAP_SPIRAM`) alongside total `free` and `min-free` (`MALLOC_CAP_8BIT`) so you can verify DRAM headroom after boot.

---

## 7. MCP Schema & Streaming Memory Optimization (#320)

Every registered MCP tool previously retained its own heap-allocated `JsonDocument` for its `inputSchema` and copied all schemas into a single large response document during `tools/list`. On DRAM-constrained boards, this consumed several kilobytes of fragmented heap per boot.

### PROGMEM Pre-Serialized Schemas

`MCPToolRegistry` provides a zero-heap overload that stores a `const char*` pointer to a flash-resident JSON Schema literal in `MCPToolEntry::rawSchemaJson`:

```cpp
class ExampleMcpModule : public IMCPContributor {
public:
    void registerMCPTools(MCPToolRegistry& registry) override {
        static constexpr char kSetModeSchema[] =
            R"json({"type":"object","properties":{"mode":{"type":"string"}},"required":["mode"]})json";

        registry.addTool(
            "example_set_mode",
            "Set operating mode",
            kSetModeSchema,
            [](void* ctx, JsonObject& params, JsonObject& result) {
                (void)ctx;
                result["mode"] = params["mode"] | "auto";
            },
            this,
            true
        );
    }
};
```

- **Zero heap per tool:** `MCPToolEntry::rawSchemaJson` points directly into `.rodata` (flash). Calling the 5-argument `addTool(name, description, handler, context, mutatesState)` uses the shared empty object schema (`MCPToolEntry::kDefaultEmptySchemaJson`).
- **Backwards compatibility:** Downstream modules that still pass a `const JsonDocument&` hit the legacy overload, which serializes the schema once into `MCPToolEntry::legacySchemaJson` instead of keeping a live `JsonDocument` pool. `MCPToolEntry::getSchemaJson()` resolves `rawSchemaJson`, then `legacySchemaJson`, then the empty-object fallback.

### Streaming `tools/list` & Serial Overflow Protection

- **Streaming `tools/list`:** `MCPServer::_handleToolsList()` writes the JSON-RPC envelope directly to `Print& out` and iterates tool-by-tool using a single short-lived `JsonDocument` per entry with `toolDoc["inputSchema"] = ArduinoJson::serialized(tool.getSchemaJson())`. Peak heap during `tools/list` is bounded by one tool entry rather than the entire registry.
- **Serial input overflow (`-32600`):** `MCPServer::tick()` enforces a `kMaxInputLen` (`8192`-byte) line limit on `Serial`. When an incoming line exceeds `8192` bytes, the oversized buffer is discarded and, upon receiving `\n`, `MCPServer` emits a JSON-RPC `Invalid Request: input buffer overflow` error response (code `-32600`, `id: null`) instead of silently dropping the request, then resets cleanly for subsequent lines.

---

## 8. Flash Size Budgeting

Effective flash management determines how large your firmware can grow and whether OTA (Over-The-Air) updates are possible. OTA requires **two app partitions of equal size** — so a 2 MB firmware needs at least 4 MB of flash just for code.

### Partition Schemes by Variant

| Flash Size | Variant | Partition Scheme | App Partition | LittleFS / Data Partitions |
| :--- | :--- | :--- | :--- | :--- |
| **4 MB** | ESP32 Classic (`esp32dev`) | `hardware/esp32dev/partitions.csv` | `1.5 MiB` (`0x180000` = `1,572,864` B) per OTA slot (`app0`/`app1`) | `config` `0x40000` (256 KB), `storage` `0x20000` (128 KB), `coredump` `0x10000` (64 KB) |
| **8 MB** | ESP32-S3 | `default_8MB.csv` | ~3.0 MB per app partition | Generous |
| **16 MB** | ESP32-S3 Nano (`esp32s3nano`) | `hardware/esp32s3nano/partitions.csv` | `4.0 MiB` (`0x400000`) per OTA slot (`app0`/`app1`) | `config` `0x100000` (1 MiB), `storage` `0x2C0000` (2.75 MiB), `coredump` `0x10000` (64 KB) |

Select the scheme in `platformio.ini`:

```ini
; For generic 4 MB ESP32 (esp32dev)
board_build.partitions = hardware/esp32dev/partitions.csv
```

### Lean `esp32dev` Tuning Profile (`#361`)

With OTA enabled (`[env:esp32dev_ota]`), the measured `esp32dev` firmware sits at **92.6%** of the `1.5 MiB` (`0x180000`) app slot:

- `pio_build(environment: "esp32dev_ota")`: RAM `66,248` bytes, Flash (PlatformIO summary) `1,455,795` bytes
- `firmware.bin`: **`1,456,192` bytes** against **`1,572,864` bytes** (`113.9 KB` free; prior `#361` baseline on `8ff36e65` was `1,456,128` bytes)

Check app-slot usage locally with `scripts/check_firmware_size.py` (CI warns above `85%` and fails above `98%`):

```bash
python3 scripts/check_firmware_size.py --project-dir . --env esp32dev_ota --warn-pct 85 --fail-pct 98
```

```text
[WARNING] esp32dev_ota: 1456192 / 1572864 bytes (92.6% used, 113.9 KB free) [slot app0/ota_0, warn > 85.0%]
```

To reclaim flash headroom on 4 MB `esp32dev` builds without resizing partitions:

| Knob | Recommendation | Trade-off / Notes |
| :--- | :--- | :--- |
| `CORE_DEBUG_LEVEL` / `CONFIG_LOG_MAXIMUM_LEVEL` | Reduce from `3` (`INFO`) to `2` (`WARN`) or `1` (`ERROR`) | `CORE_DEBUG_LEVEL` (in `platformio.ini`) controls Arduino `log_*` macros (`log_e`/`log_w`/`log_i`/`log_d`/`log_v`); `CONFIG_LOG_MAXIMUM_LEVEL` (in `sdkconfig.defaults`) controls ESP-IDF `ESP_LOGI`/`ESP_LOGW` format strings and call sites |
| TLS certificate bundle | Keep `CONFIG_MBEDTLS_CERTIFICATE_BUNDLE=y` + `CONFIG_MBEDTLS_CERTIFICATE_BUNDLE_DEFAULT_CMN=y` (~16 KB); avoid `DEFAULT_FULL` (~62 KB) | Do **NOT** set `CONFIG_MBEDTLS_CERTIFICATE_BUNDLE_DEFAULT_NONE=y` (`sdkconfig.defaults:232-233`: ESP-IDF CMake `.S` bug). `CONFIG_MBEDTLS_CERTIFICATE_BUNDLE=n` saves ~16 KB only if manual CA pinning is used and nothing calls `esp_crt_bundle_attach()`. |
| U8G2 fonts | Keep `-DU8G2_WITHOUT_FONT_ROTATION` and `-DU8G2_WITHOUT_UNICODE`; avoid linking unused large fonts | Preserves flash without affecting core glyph rendering |
| Optional modules | Drop `-D WITH_MCP`, `-D WITH_AUDIT`, or `-D WITH_HOMEASSISTANT` if not needed by the consumer app | Disables unused APIs, registries, and handlers |
| Compiler flag | Use `-Os` (optimise for size) | Slightly slower hot paths vs `-O2` |

> [!NOTE]
> Shrinking `config` or `storage` in `hardware/esp32dev/partitions.csv` to enlarge `app0`/`app1` is intentionally **not** done here — resizing partitions is a breaking flash layout migration for existing deployed devices.

### Firmware Size Monitoring

Keep compiled firmware **below 2.0 MB** if possible. Monitor firmware size in your build output:

```
RAM:   [===       ]  32.5% (used 106692 bytes from 327680 bytes)
Flash: [========  ]  78.3% (used 1632456 bytes from 2085888 bytes)
```

### Compiler Flags for Size Reduction

| Flag | Purpose | Trade-off |
| :--- | :--- | :--- |
| `-Os` | Optimise for size | Slightly slower execution |
| `-O2` | Optimise for speed | Larger binary |

Configure in `platformio.ini`:

```ini
build_unflags = -O2
build_flags = -Os
```

### Stripping Unused ESP-IDF Components

Disable unused features in `sdkconfig` to reduce binary size:
- Disable Bluetooth if you only use WiFi.
- Disable unused network protocols (PPP, SLIP).
- Disable ESP-MQTT if you don't use MQTT.

---

## 9. Profiling Techniques

You cannot optimise what you cannot measure. The ESP32 provides several built-in profiling mechanisms.

### Measuring Heap Usage

Use `heap_caps_get_free_size()` before and after large operations to identify leaks or excessive consumption:

```cpp
#include <esp_heap_caps.h>

// Profile a specific operation
size_t before = heap_caps_get_free_size(MALLOC_CAP_INTERNAL);

// ... perform operation (JSON parse, HTTPS fetch, etc.) ...

size_t after = heap_caps_get_free_size(MALLOC_CAP_INTERNAL);
ESP_LOGI(TAG, "Operation consumed %d bytes of heap", (int)(before - after));
```

### Measuring Stack Usage

FreeRTOS tasks have a fixed stack size. Use `uxTaskGetStackHighWaterMark()` to check how close a task came to overflowing:

```cpp
UBaseType_t highWaterMark = uxTaskGetStackHighWaterMark(NULL);
ESP_LOGI(TAG, "Task stack high water mark: %u words (%u bytes)",
         highWaterMark, highWaterMark * 4);
```

> [!NOTE]
> The returned value is in **words** (4 bytes each on ESP32), not bytes. Multiply by 4 to get the byte count. Check ESP-IDF documentation for your specific port.

### Measuring Execution Time
 
 Profile `tick()` functions and rendering loops to ensure they stay within the **mandatory 10ms budget** (as per the `ITickable` contract):
 
 ```cpp
 #include <esp_timer.h>
 
 int64_t start = esp_timer_get_time();  // Microseconds since boot
 
 // ... code to measure ...
 
 int64_t elapsed = esp_timer_get_time() - start;
 if (elapsed > 10000) {  // 10ms = 10000µs
     ESP_LOGW(TAG, "tick() exceeded 10ms budget: %u µs", static_cast<unsigned>(elapsed));
 }
 ```

### FreeRTOS Runtime Stats

If `configGENERATE_RUN_TIME_STATS` is enabled in `sdkconfig`, dump CPU utilisation per task:

```cpp
char statsBuffer[1024];
vTaskGetRunTimeStats(statsBuffer);
ESP_LOGI(TAG, "Task Stats:\n%s", statsBuffer);
```

This is critical for identifying tasks that are starving the idle task or triggering the Task Watchdog Timer (TWDT).

### Profiling Workflow

```mermaid
flowchart TD
    A["Suspect performance issue"] --> B["Measure free heap<br>heap_caps_get_free_size()"]
    B --> C{"Free heap < 50 KB?"}
    C -->|Yes| D["Check largest block<br>heap_caps_get_largest_free_block()"]
    C -->|No| E["Measure tick() duration<br>esp_timer_get_time()"]
    D --> F{"Fragmented?<br>Total >> Largest"}
    F -->|Yes| G["Review tick() for<br>dynamic allocations"]
    F -->|No| H["Identify large consumers<br>Profile before/after operations"]
    E --> I{"tick() > 10ms?"}
    I -->|Yes| J["Move blocking I/O to<br>IDataSource / FreeRTOS task"]
    I -->|No| K["Check stack usage<br>uxTaskGetStackHighWaterMark()"]
```

---

## See Also

- [Architecture Overview](architecture-overview.md) — System design and lifecycle
- [Coding Patterns](coding-patterns.md) — Modules vs Libraries, SOLID, anti-patterns
- [Embedded Safety](embedded-safety.md) — Thread safety, memory rules, power management
- [Scheduling Data Fetches](scheduling-data-fetches.md) — `IDataSource` and `DataManager`
- [Build System](build-system.md) — PlatformIO configuration
