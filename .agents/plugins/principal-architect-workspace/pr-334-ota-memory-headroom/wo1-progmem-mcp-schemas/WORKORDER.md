---
schema_version: 1
wo_id: WO-334.1
pr_id: PR-334
title: PROGMEM pre-serialized MCP schemas, streaming tools/list, and Serial overflow
  error (#320)
complexity: architect
status: COMPLETED
allowed_files:
- include/interfaces/IMCPContributor.hpp
- lib/DisplayServiceHelper/DisplayServiceHelper.cpp
- modules/MCPServer/MCPToolRegistry.hpp
- modules/MCPServer/MCPToolRegistry.cpp
- modules/MCPServer/MCPServer.hpp
- modules/MCPServer/MCPServer.cpp
- modules/MCPServer/MCPBuiltinTools.cpp
- modules/OTAUpdateManager/OTAUpdateManager.cpp
- modules/WifiManager/WifiManager.cpp
- modules/ConfigManager/ConfigManager.cpp
- modules/KeyManager/KeyManager.cpp
- modules/BLEManager/BLEManager.cpp
- modules/HomeAssistant/HomeAssistant.cpp
- modules/AuditModule/AuditModule.cpp
- modules/LVGLDisplay/LVGLDisplay.cpp
- modules/EncoderModule/EncoderModule.cpp
- modules/ButtonModule/ButtonModule.cpp
- test/stubs/platform/Arduino.h
- test/test_unit/test_mcpServer/test_mcpServer.cpp
forbidden_files:
- docs/design_specification.md
- README.md
- modules/U8G2Display/
- modules/U8G2GLDisplay/
- THIRD-PARTY-NOTICES.md
- test/render/
- scripts/deploy_release.py
- modules/BLEManager/README.md
required_skills:
- embedded-systems
- framework-expert
- pio-antigravity
verification_command: python3 scripts/check_newlib_printf.py && python3 scripts/lint_includes.py
  && python3 scripts/doc_lint.py && python3 scripts/check_doc_cpp_samples.py
max_attempts: 5
max_structural_failures: 2
spec_hash: 9ec4a41c2376c0091d4b53eb56d9c341f69bbc91e35daf99089812736347dbe3
completion:
  status: COMPLETED
  attempt_num: 2
  receipt_id: rcpt_61c6f859a44b
  commit_sha: 36aa9cf062d8ca3ee060f9e9a2165c95c3608365
  files_modified:
  - include/interfaces/IMCPContributor.hpp
  - lib/DisplayServiceHelper/DisplayServiceHelper.cpp
  - modules/AuditModule/AuditModule.cpp
  - modules/BLEManager/BLEManager.cpp
  - modules/ButtonModule/ButtonModule.cpp
  - modules/ConfigManager/ConfigManager.cpp
  - modules/EncoderModule/EncoderModule.cpp
  - modules/HomeAssistant/HomeAssistant.cpp
  - modules/KeyManager/KeyManager.cpp
  - modules/LVGLDisplay/LVGLDisplay.cpp
  - modules/MCPServer/MCPBuiltinTools.cpp
  - modules/MCPServer/MCPServer.cpp
  - modules/MCPServer/MCPServer.hpp
  - modules/MCPServer/MCPToolRegistry.cpp
  - modules/MCPServer/MCPToolRegistry.hpp
  - modules/OTAUpdateManager/OTAUpdateManager.cpp
  - modules/WifiManager/WifiManager.cpp
  - test/stubs/platform/Arduino.h
  - test/test_unit/test_mcpServer/test_mcpServer.cpp
  verification_summary: 'python3 scripts/check_newlib_printf.py && python3 scripts/lint_includes.py
    && python3 scripts/doc_lint.py && python3 scripts/check_doc_cpp_samples.py: ======================================================================'
  out_of_scope_findings: []
  escalation_request: null
  decisions_made: []
  dead_ends: []
---

# WO-334.1 — PROGMEM pre-serialized MCP schemas, streaming tools/list, and Serial overflow error (#320)

## 1. Role & Objective

You are executing `WO-334.1` on branch `feat/pr-334-ota-memory-headroom` for `PR-334` (`prog-ota-stabilisation`). Your objective is to resolve `#320`: replace per-tool `JsonDocument` schema allocations in `MCPToolRegistry` with flash-resident (`const char*`) pre-serialized JSON schema literals, preserve backwards compatibility for the legacy `const JsonDocument&` overload (used by `U8G2Display` outside this PR), migrate `MCPBuiltinTools` and all in-scope module contributors, stream `tools/list` in `MCPServer`, and emit an explicit JSON-RPC error on Serial input buffer overflow.

## 2. Strict Boundary Box & Constraints

- **Allowed files (`allowed_files`):** Modify ONLY the files listed in `allowed_files` frontmatter above, plus Part II (`completion`, and `## Completion Report`) of this `WORKORDER.md`.
- **Forbidden files (`forbidden_files`):** NEVER touch `modules/U8G2Display/`, `modules/U8G2GLDisplay/`, `modules/BLEManager/README.md`, `docs/design_specification.md`, `README.md`, `THIRD-PARTY-NOTICES.md`, `test/render/`, `scripts/deploy_release.py`, or any path outside `allowed_files`.
- **Backwards Compatibility:** `modules/U8G2Display/U8G2Display.cpp` calls `registry.addTool(name, desc, controlSchema, ...)` with a `const JsonDocument&`. Retain that `const JsonDocument&` overload cleanly so `U8G2Display` compiles and works without modification.
- **Newlib-Nano:** Strictly obey `%u` + `static_cast<unsigned>(...)` for `size_t`. Never use `%zu`, `%llu`, or `PRI*64`.
- **GRAVE-05:** Never store `std::function` members.
- **ArduinoJson v7 `char[N]` Rule:** Cast stack `char[N]` buffers with `static_cast<const char*>(...)` when assigning to `JsonDocument`/`JsonObject`.
- **Tooling:** Use `pio-antigravity_pio` MCP tools (`pio_test`, `pio_build`) for all GoogleTests and compilation checks. Never run raw `pio` CLI.

## 3. Technical Specification & Checklist

### 3.1 `MCPToolRegistry` Flash-Resident Schemas (`modules/MCPServer/MCPToolRegistry.hpp` & `.cpp`)
1. Remove the persistent `JsonDocument inputSchema` member from `MCPToolEntry`. Replace with:
   - `const char* rawSchemaJson = nullptr;` (points to static/flash-resident JSON literal — zero heap allocation!)
   - `std::string legacySchemaJson;` (populated ONLY by the backwards-compatible `const JsonDocument&` overload; remains empty SSO string for all `const char*` / empty-schema registrations)
   - `const char* getSchemaJson() const` returning `rawSchemaJson` if non-null and non-empty, else `!legacySchemaJson.empty() ? legacySchemaJson.c_str() : kDefaultEmptySchemaJson` (`R"({"type":"object","properties":{}})"`).
2. Add the new overload:
   ```cpp
   void addTool(const char* name,
                const char* description,
                const char* inputSchemaJson,
                MCPToolHandler handler,
                void* context = nullptr,
                bool mutatesState = false);
   ```
   - Null/empty `inputSchemaJson` defaults to `kDefaultEmptySchemaJson`.
   - Null `name` / `description` guarded to `""`.
3. Update the 5-arg overload (`addTool(name, description, handler, context, mutatesState)`) to delegate directly to the `const char*` overload passing `kDefaultEmptySchemaJson` — zero `JsonDocument` constructed!
4. Retain the legacy `const JsonDocument& inputSchema` overload: serialize `inputSchema` once into `entry.legacySchemaJson` (`serializeJson(inputSchema, entry.legacySchemaJson)`) and set `entry.rawSchemaJson = nullptr` so legacy callers (`U8G2Display`, external consumers) compile unchanged and avoid retaining a `JsonDocument` pool.
5. Update `include/interfaces/IMCPContributor.hpp` Doxygen comments to document the preferred `const char* inputSchemaJson` PROGMEM/static literal pattern while noting the legacy `const JsonDocument&` overload remains supported.

### 3.2 `MCPServer` Streaming `tools/list` & Serial Overflow Error (`modules/MCPServer/MCPServer.hpp` & `.cpp`)
1. **`_handleToolsList(const JsonDocument& req, Print& out)`:**
   - Eliminate the monolithic `JsonDocument resp` that duplicated every tool and schema in RAM.
   - Stream the JSON-RPC envelope directly to `out`:
     - Write `{"jsonrpc":"2.0","id":`, then serialize `req["id"]` (`out.print("null")` if `req["id"].isNull()`, else `serializeJson(req["id"], out)`), then write `,"result":{"tools":[`.
     - For each `tool` in `_registry.getTools()`:
       - Emit `,` between entries (`i > 0`).
       - Use a small local `JsonDocument toolDoc` (one tool at a time):
         ```cpp
         JsonDocument toolDoc;
         toolDoc["name"]         = tool.name;
         toolDoc["description"]  = tool.description;
         toolDoc["inputSchema"]  = ArduinoJson::serialized(tool.getSchemaJson());
         toolDoc["mutatesState"] = tool.mutatesState;
         serializeJson(toolDoc, out);
         ```
     - Write `]}}` to close the JSON-RPC response.
2. **`MCPServer::tick()` Serial Input Overflow Error:**
   - Add `bool _inputOverflowed = false;` member to `MCPServer` in `MCPServer.hpp`.
   - In `MCPServer::tick()`:
     - When `c == '\r'`, ignore or handle gracefully; when `c == '\n'`:
       - If `_inputOverflowed`: reset `_inputOverflowed = false; _inputBuffer.clear();`, log `ESP_LOGW(TAG, "Serial input overflow (>%u bytes) — returning JSON-RPC error", static_cast<unsigned>(kMaxInputLen));`, emit an explicit JSON-RPC error response to `Serial` via `_sendError(-32600, "Invalid Request: input buffer overflow", nullId, Serial); Serial.println();`.
       - Else: `_processLine(_inputBuffer.c_str()); _inputBuffer.clear();`.
     - When `c != '\n'` and `!_inputOverflowed`:
       - If `_inputBuffer.size() < kMaxInputLen`: `_inputBuffer += c;`
       - Else: `_inputOverflowed = true; _inputBuffer.clear();` (reclaim partial buffer immediately and drain until `\n`).

### 3.3 Migrate `MCPBuiltinTools` & In-Scope Contributors to Static JSON Schema Literals
Replace every `JsonDocument` schema builder (and use `static constexpr char k...Schema[] = R"({...})";`) in:
- `modules/MCPServer/MCPBuiltinTools.cpp`: `system_info` (5-arg), `get_config`, `set_config`, `patch_config`, `reboot` (5-arg), `get_debug_logs`, `list_tools` (5-arg), `get_data_sources` (5-arg).
- `lib/DisplayServiceHelper/DisplayServiceHelper.cpp`: `capture_display` (`R"({"type":"object","properties":{}})"` or 5-arg).
- `modules/OTAUpdateManager/OTAUpdateManager.cpp`: `ota_get_status`, `ota_check_now`, `ota_trigger_update`.
- `modules/WifiManager/WifiManager.cpp`: `wifi_get_status`, `wifi_scan_networks`, `wifi_forget`.
- `modules/ConfigManager/ConfigManager.cpp`: `config_get_schema_version`, `config_factory_reset`.
- `modules/KeyManager/KeyManager.cpp`: `key_list`, `key_get`, `key_add`, `key_delete`.
- `modules/BLEManager/BLEManager.cpp`: `ble_status`, `ble_scan`, `ble_pair`, `ble_forget`.
- `modules/HomeAssistant/HomeAssistant.cpp`: `ha_get_discovery_status`, `ha_get_state`, `ha_call_service` (provide explicit schemas for `entity_id` / `payload` on `ha_get_state` and `ha_call_service`, and static empty/5-arg on `ha_get_discovery_status`).
- `modules/AuditModule/AuditModule.cpp`: `get_audit_log`, `clear_audit_log`.
- `modules/LVGLDisplay/LVGLDisplay.cpp`: `display_status`, `display_control`.
- `modules/EncoderModule/EncoderModule.cpp`: `encoder_status`.
- `modules/ButtonModule/ButtonModule.cpp`: `button_status`.

Verify every schema JSON string literal is valid JSON with exact property names, types, descriptions, enums, and `required` arrays preserved from the original `JsonDocument` builders!

### 3.4 Native Stub & GoogleTest Coverage
1. `test/stubs/platform/Arduino.h`: enhance `MockSerial` with `feedInput(const std::string& data)` (feeding an internal `_input` queue/index), `available()`, and `read()` so `MCPServer::tick()` can be driven deterministically in native tests.
2. `test/test_unit/test_mcpServer/test_mcpServer.cpp`: add tests for:
   - `const char*` `addTool` overload (`rawSchemaJson != nullptr`, `legacySchemaJson.empty()`, `tools/list` emits exact schema).
   - Legacy `const JsonDocument&` `addTool` overload backwards compatibility (`tools/list` emits exact serialized schema).
   - Streaming `tools/list` validity across integer, string, and null JSON-RPC `id`s, verifying all built-in + `KeyManager` tool schemas parse as valid JSON objects with expected `properties` / `required`.
   - `MCPServer::tick()` Serial input buffer overflow (`> 8192` chars + `\n`) emits JSON-RPC `-32600` error response and recovers cleanly on the next valid `ping` line.

## 4. Verification & Acceptance Criteria

1. Run `verification_command`: `python3 scripts/check_newlib_printf.py && python3 scripts/lint_includes.py && python3 scripts/doc_lint.py && python3 scripts/check_doc_cpp_samples.py` — must exit 0.
2. Run native GoogleTests via `pio-antigravity_pio` `pio_test` (`environment="native"`) for:
   - `test_mcpServer`
   - `test_otaUpdateManager`
   - `test_bleManager`
   - `test_application`
   All must pass 100%.
3. Build check via `pio_build` for `esp32s3nano` and `crowpanel-128-rotary` (ensuring `LVGLDisplay`, `EncoderModule`, `ButtonModule`, `U8G2Display` legacy overload, and all contributors compile cleanly!).
4. Update Part II (`completion` + `## Completion Report`) of this `WORKORDER.md`, and run `pa wo verify WO-334.1`.

---

## Completion Report

### Summary of Changes
Implemented `#320` across `MCPToolRegistry`, `MCPServer`, `MCPBuiltinTools`, `DisplayServiceHelper`, all in-scope module MCP contributors, `MockSerial`, and unit tests:

1. **`MCPToolRegistry` Flash-Resident Schemas (`modules/MCPServer/MCPToolRegistry.hpp`, `modules/MCPServer/MCPToolRegistry.cpp`, `include/interfaces/IMCPContributor.hpp`):**
   - Removed persistent `JsonDocument inputSchema` from `MCPToolEntry`; replaced with `const char* rawSchemaJson = nullptr`, `std::string legacySchemaJson`, `kDefaultEmptySchemaJson`, and `getSchemaJson() const`.
   - Added `addTool(name, description, const char* inputSchemaJson, handler, context, mutatesState)` overload with null/empty guards.
   - Updated the 5-arg `addTool()` overload to delegate directly to `kDefaultEmptySchemaJson` with zero `JsonDocument` construction.
   - Retained the legacy `const JsonDocument& inputSchema` overload, serializing once into `legacySchemaJson` with `rawSchemaJson = nullptr` so `U8G2Display` and external callers remain compatible unchanged.
   - Updated `IMCPContributor.hpp` Doxygen comments to document the preferred static literal pattern and legacy overload support.

2. **`MCPServer` Streaming `tools/list` & Serial Overflow Error (`modules/MCPServer/MCPServer.hpp`, `modules/MCPServer/MCPServer.cpp`):**
   - Rewrote `_handleToolsList()` to stream the JSON-RPC envelope directly to `Print& out` one tool at a time using `ArduinoJson::serialized(tool.getSchemaJson())`, eliminating the monolithic `JsonDocument` copy.
   - Added `_inputOverflowed` to `MCPServer` and updated `MCPServer::tick()` to ignore `\r`, reclaim `_inputBuffer` immediately on overflow (`> 8192` bytes), drain until `\n`, log `ESP_LOGW`, and emit JSON-RPC `-32600` (`"Invalid Request: input buffer overflow"`) before recovering cleanly on the next line.

3. **Static JSON Schema Literal Migration:**
   - Migrated `modules/MCPServer/MCPBuiltinTools.cpp` (`get_config`, `set_config`, `patch_config`, `get_debug_logs`), `lib/DisplayServiceHelper/DisplayServiceHelper.cpp` (`capture_display`), `modules/OTAUpdateManager/OTAUpdateManager.cpp` (`ota_trigger_update`), `modules/KeyManager/KeyManager.cpp` (`key_list`, `key_get`, `key_add`, `key_delete`), `modules/BLEManager/BLEManager.cpp` (`ble_scan`, `ble_pair`, `ble_forget`), `modules/HomeAssistant/HomeAssistant.cpp` (`ha_get_state`, `ha_call_service`), `modules/AuditModule/AuditModule.cpp` (`get_audit_log`), and `modules/LVGLDisplay/LVGLDisplay.cpp` (`display_control`) to `static constexpr char k...Schema[] = R"json({...})json";`.
   - Verified `modules/WifiManager/WifiManager.cpp`, `modules/ConfigManager/ConfigManager.cpp`, `modules/EncoderModule/EncoderModule.cpp`, and `modules/ButtonModule/ButtonModule.cpp` use 5-arg `addTool()` (zero `JsonDocument`, delegating to `kDefaultEmptySchemaJson`).

4. **Native Stub & GoogleTest Coverage (`test/stubs/platform/Arduino.h`, `test/test_unit/test_mcpServer/test_mcpServer.cpp`):**
   - Added `feedInput()`, `clearInput()`, and functional `available()` / `read()` to `MockSerial`.
   - Added 4 tests in `McpSchemaAndStreamingTest`: `RawSchemaOverloadZeroHeapAndEmitsExactSchema`, `LegacyJsonDocumentOverloadBackwardsCompatible`, `StreamingToolsListValidAcrossIdTypesAndBuiltinPlusKeyManagerSchemas`, and `SerialInputOverflowEmitsJsonRpcErrorAndRecovers`.

### Modified Files
- `include/interfaces/IMCPContributor.hpp`
- `lib/DisplayServiceHelper/DisplayServiceHelper.cpp`
- `modules/MCPServer/MCPToolRegistry.hpp`
- `modules/MCPServer/MCPToolRegistry.cpp`
- `modules/MCPServer/MCPServer.hpp`
- `modules/MCPServer/MCPServer.cpp`
- `modules/MCPServer/MCPBuiltinTools.cpp`
- `modules/OTAUpdateManager/OTAUpdateManager.cpp`
- `modules/KeyManager/KeyManager.cpp`
- `modules/BLEManager/BLEManager.cpp`
- `modules/HomeAssistant/HomeAssistant.cpp`
- `modules/AuditModule/AuditModule.cpp`
- `modules/LVGLDisplay/LVGLDisplay.cpp`
- `test/stubs/platform/Arduino.h`
- `test/test_unit/test_mcpServer/test_mcpServer.cpp`

### Decisions Made (`decisions_made`)
- Used `R"json(...)json"` raw string delimiters for all static JSON schema literals rather than `R"(...)"` so parenthesized phrases inside schema descriptions (e.g., `(e.g. "wifi")`, `(default 20)`, `(max 64 chars)`) cannot prematurely terminate the C++ raw string literal.
- Defined `kDefaultEmptySchemaJson` as `static constexpr const char*` directly on `MCPToolEntry` (valid C++17 inline static constexpr) with inline `getSchemaJson()`, keeping `MCPToolEntry` header-only for lookup/inspection while avoiding any `JsonDocument` member.
- Handled `\r` in `MCPServer::tick()` by skipping it on both normal and overflowed lines so CRLF serial clients do not consume buffer budget or pollute `_inputBuffer`.

### Dead Ends (`dead_ends`)
- Initial `R"({...})"` raw string literals failed native compilation in `MCPBuiltinTools.cpp`, `AuditModule.cpp`, `KeyManager.cpp`, and `BLEManager.cpp` because `)"` sequences inside schema `description` fields terminated the raw string literal early; resolved immediately by switching to `R"json(...)json"`.

### Verification Results
- **Verification Scripts (`verification_command`):**
  - `python3 scripts/check_newlib_printf.py`: OK (0 violations)
  - `python3 scripts/lint_includes.py`: Passed (0 boundary violations, 0 circular dependencies)
  - `python3 scripts/doc_lint.py`: Passed (exit 0)
  - `python3 scripts/check_doc_cpp_samples.py`: Passed (36 files scanned, 49 contracts passed, 42 samples passed, 0 failed)
- **Native GoogleTests (`pio_test`, `environment="native"`):**
  - `test_unit/test_mcpServer`: 81/81 passed
  - `test_unit/test_otaUpdateManager`: 37/37 passed
  - `test_unit/test_bleManager`: 66/66 passed
  - `test_unit/test_application`: 54/54 passed
- **Firmware Builds (`pio_build`):**
  - `esp32s3nano`: Succeeded (RAM: 61088 bytes | Flash: 1381267 bytes)
  - `crowpanel-128-rotary`: Succeeded (RAM: 65172 bytes | Flash: 1913799 bytes)
