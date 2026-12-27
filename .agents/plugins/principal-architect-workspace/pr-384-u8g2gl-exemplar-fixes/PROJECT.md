---
schema_version: 1
charter:
  pr_id: PR-384
  programme_id: prog-u8g2gl-display
  slug: pr-384-u8g2gl-exemplar-fixes
  title: 'fix(display,sample-app): fix hardware timing/SPI/unicode bugs and elevate
    U8G2GLDisplay to exemplar quality'
  branch: feat/pr-384-u8g2gl-exemplar-fixes
  base_branch: feat/pr-383-u8g2gl-flash-quick-wins
  depends_on:
  - PR-383
  allowed_modules:
  - modules/U8G2GLDisplay/
  - lib/DisplayServiceHelper/
  - uidesign/ssd1322-256x64/u8g2gl/
  - sample-app/
  - web/display/display.js
  - include/interfaces/IBootReporter.hpp
  - include/types/BootBranding.h
  - include/utils/BufferStream.h
  - test/test_unit/test_u8g2glDisplay/
  - test/test_unit/test_mcpServer/
  - test/test_unit/test_displayServiceHelper/
  - test/test_helpers/
  - test/render/
  - scripts/check_doc_cpp_samples.py
  - .github/workflows/ci.yml
  - docs/developer/sample-app-walkthrough.md
  - docs/developer/adr/adr-u8g2gl-display-integration.md
  - CHANGELOG.md
  required_skills:
  - embedded-systems
  - framework-expert
  - pio-antigravity
  verification_floor:
  - python3 scripts/check_newlib_printf.py && python3 scripts/doc_lint.py && python3
    scripts/check_doc_cpp_samples.py && /usr/local/bin/python3 -m pytest scripts/tests/
    && python3 scripts/run_web_tests.py && node /Users/mcneillm/Documents/Projects/U8G2GL/cli/dist/node/cli.js
    validate uidesign/ssd1322-256x64/u8g2gl && node /Users/mcneillm/Documents/Projects/U8G2GL/cli/dist/node/cli.js
    generate --check uidesign/ssd1322-256x64/u8g2gl && node /Users/mcneillm/Documents/Projects/U8G2GL/cli/dist/node/cli.js
    validate sample-app/uidesign/ssd1322-256x64/u8g2gl && node /Users/mcneillm/Documents/Projects/U8G2GL/cli/dist/node/cli.js
    generate --check sample-app/uidesign/ssd1322-256x64/u8g2gl
  charter_locked: true
  charter_hash: 44db84dce31b0e82c6229dad6ff7d6e92c5c64642e63b7e5a2af851a3a6a8aaf
status: AUDIT_APPROVED
approved_at: '2026-12-27T18:18:57.874604Z'
github_pr: null
work_orders:
- id: WO-384.1
  slug: wo1-display-service-helper-deferred-brightness
  title: Add optional deferred brightness callback hook to DisplayServiceHelper
  complexity: standard
  status: COMPLETED
  attempts: 1
  commit_sha: 857ef9e5170f9e9f55352859dcc5288aa3ea8ce1
- id: WO-384.2
  slug: wo2-xml-glyph-boxes-and-render-harness
  title: Fix XML vertical glyph-box clipping, diagnostics dots mode, and render harness
    geometry
  complexity: standard
  status: COMPLETED
  attempts: 1
  commit_sha: a8fc6569d53e9564eb8c0370a53a80da5a81454b
- id: WO-384.3
  slug: wo3-u8g2gl-core-fixes-and-split
  title: Core U8G2GLDisplay P0/P1/P2 timing, SPI safety, screensaverPolicy, and exemplar
    split
  complexity: architect
  status: COMPLETED
  attempts: 1
  commit_sha: ba85d55e464331547a4b6643960c17f64a27fac4
- id: WO-384.4
  slug: wo4-sample-app-weather-and-button-fixes
  title: Fix sample-app Unicode degree glyph, WeatherModule precondition thrash, zero-heap
    tick, and button handler
  complexity: standard
  status: COMPLETED
  attempts: 1
  commit_sha: ea3ec9e7acb747dac7d4d2246208bfa4a32b9bdd
- id: WO-384.5
  slug: wo5-test-hygiene-and-regression-suite
  title: Deduplicate native U8g2 test stubs and add comprehensive PR-384 regression
    tests
  complexity: standard
  status: COMPLETED
  attempts: 1
  commit_sha: 2132653eb616cca983a7fbfc5de39120fab8c8d7
- id: WO-384.6
  slug: wo6-ci-loose-ends-and-docs
  title: CI WITH_U8G2GL_INPUT host check, loose-end cleanups, and docs/ADR/CHANGELOG
    updates
  complexity: standard
  status: COMPLETED
  attempts: 1
  commit_sha: cab4bcc6058fc154f6cb6070566a07f31d5c4385
---

# PR-384 — fix(display,sample-app): fix hardware timing/SPI/unicode bugs and elevate U8G2GLDisplay to exemplar quality

## 1. PR Charter: Scope, Goals, & Non-Goals

> Logical programme slot: **`PR-U8G2GL-05`** (stacked on `PR-383` @ `b43a81308d1315c5af24250a1c62476492621691`).
> Triggered by live `esp32s3nano` (`v1.0.2-dev.4`) hardware bench testing and adversarial Principal-Engineer review (`cbac3e14-e669-4786-b165-5cb08f0a9f03`). User explicitly approved all fixes. Leaves `PR-380..PR-383` untouched at `AUDIT_APPROVED`.

### Scope & Goals
1. **P0 Clock-Skew Underflow & Uniform 32-Bit `uint32_t` Monotonic Timestamps:**
   - Convert all monotonic ms timestamps/intervals in `U8G2GLScreensaverController`, `U8G2GLCarouselEngine`, `U8G2GLDisplay`, `SystemScreens`, and `DiagnosticsScreen` from `unsigned long` (64-bit on LP64 host!) to `uint32_t`.
   - Latch `_lastActivityMs = currentMs` inside `U8G2GLScreensaverController::tick(currentMs)` via atomic `_activityResetPending` (mirroring `LVGLDisplay`), pass `now` into `_drainPendingEvents(now)`, and guard monotonic subtractions with wrap-safe signed check `static_cast<int32_t>(currentMs - lastMs) < 0` → `0`.
   - Fix `U8G2GLScreensaverController` `blankTimeout == 0` ("Never" must NOT blank!) and wire `screensaverPolicy` (`"DimOnly"` | `"FullSleep"`) end-to-end across `applyConfig`, `serializeConfig`, `resetConfig`, `/api/display/status`, `/api/display/sleep`, and MCP `display_status`/`display_control`.
2. **P0 Thread-Safe Brightness Route (`DisplayServiceHelper`):**
   - Add an optional deferred brightness callback/handler hook on `DisplayServiceHelper::registerBrightnessRoute()` (preserving backward compatibility for `LVGLDisplay` and existing tests!) so `U8G2GLDisplayModule` enqueues `PendingControlCommand{hasBrightness=true, persist=true}` instead of invoking `_u8g2.setContrast()`, `_syncStatusSnapshot()`, and `saveModuleConfig()` directly on the 8 KiB `httpd` task.
3. **P0/P1 `sample-app` Weather Fixes (`°C` Unicode, Precondition Thrash, Zero-Heap `tick()`, Button Handler):**
   - Remove `-DU8G2_WITHOUT_UNICODE` from `sample-app/platformio.ini` so `u8g2_font_helvB14_tf` renders real `°C` / `°F` via `drawUTF8()` (verified live on `esp32s3nano`: `-DU8G2_WITHOUT_UNICODE` truncated `"9.7 °C"` to `"9.7"`!). Confirm `sample-app esp32dev_all_on` stays below the 100% size gate!
   - Fix `WeatherModule` precondition hot-path thrash: cache `std::atomic<bool> _hasApiKey{false}` (and guard `_lat`/`_lon`/`_locationConfigured`/`_pollingIntervalMs` cleanly) so `PreconditionEngine` never does LittleFS reads, JSON parses, AES-GCM decrypts, or `ESP_LOGW` spam ~50–100×/sec on `loopTask`.
   - Add buffer-filling `copyUnits(char*, size_t)` and `copyCondition(char*, size_t)` to `IWeatherDataProvider` so `WeatherScreenController::tick()` is genuinely zero-heap; add `~WeatherScreenController()` RAII unsubscribe; map `"Mist"`/`"Fog"`/`"Haze"` to `UI_WEATHER_ICON_CLOUDS`.
   - Fix `sample-app/src/main.cpp` `button.click` handler (respect wake-and-swallow, carousel suspension, wrap-safe timing, and `#ifndef WITH_U8G2GL_INPUT` collision guard).
4. **P1 XML Glyph-Box Clipping & Diagnostics Polish:**
   - Fix vertical label box heights across both root and `sample-app` `uidesign/ssd1322-256x64/u8g2gl/screens/` so `helvB12_tr` (`17 px`), `helvB10_tr`/`helvR10_tr` (`15 px`), `helvR08_tr` (`11 px`), and `helvB14_tf` (`23 px`) never clip ascenders/descenders under `setFontRefHeightAll()`.
   - Switch `screen_diagnostics.xml` from `long_mode="clip"` → `long_mode="dots"`; regenerate both projects deterministically and verify `test/render/` (`16/16` PBM frames).
   - Format `WiFi.localIP()` octets directly via `snprintf` in `DiagnosticsScreen.cpp` (zero Arduino `String` alloc in `tick()`), fix `_hasRefreshed` initial refresh when `currentMillis < 1000`, and refresh `diag_hostname` on tick.
5. **P1/P2 `U8G2GLDisplay` Exemplar Refactoring & Functional Fixes:**
   - Honor `DisplayMessagePayload::durationMs` auto-expiry; preserve OTA failure reason text in `OtaProgressScreenController::setComplete(false, status)`; sync `u8g2gl_set_active_screen(target)` **before** `_drainPendingInput()` (and call `resetActivity()` once per non-empty drain); copy `AppConfiguringPayload` strings into bounded `char[]` buffers in `_onAppConfiguring`; wire `_bootLogo` (`ui_sys_boot_boot_logo.set_src(...)`) or remove dead code; remove dead `ConfiguringScreenController::_actionableGateName` and dead `DATA_SOURCE_HEALTH` / `_dataSourceUpdates` subscription; replace `_pendingPreconditionUpdates` `std::vector` with a fixed bounded `std::array`; remove redundant `vTaskDelay(1)` in `tick()`.
   - Split `U8G2GLDisplayWeb.cpp` and `U8G2GLDisplayMCP.cpp` out of monolithic `U8G2GLDisplay.cpp` (`~1,665 LOC`), extract shared `parseJsonBody()` + single-source clamping helpers, align `setSleepTimeout()`, serialize `/api/display/status` into a stack `char[384]` buffer, read MCP `display_status` consistently from `snap`, and throttle `_syncStatusSnapshot()` so idle ticks do not lock/copy ~2,000×/sec.
   - Fix `U8G2GLCarouselEngine` lifecycle (`onDeactivate()`/`onActivate()` in `remove()` & `_evictExpired()`/`_advance()`, overflow-safe `(heldMs - _intervalMs) <= _maxHoldMs`, reset `_lastRotationMs` on `resume()`).
   - Keep `WITH_U8G2GL_INPUT`-off zero-overhead parity and `u8g2gl_scroll_label.cpp.o` / `u8g2_font_helvR08_tf` at `0 B`!
6. **P2/P3 Test Hygiene, CI, & Loose-End Cleanup:**
   - Deduplicate `u8g2_native_stubs.c` / `test_native_u8g2_hooks.h` into `test/test_helpers/`.
   - Add regression tests for clock-skew underflow, true 32-bit rollover non-expiration (`0xFFFFFF00U` → `0x00000100U`), `blankTimeout == 0`, `screensaverPolicy`, `durationMs` expiry, OTA failure status, `_faultMode` input discard in `test_u8g2gl_input.cpp`, HTTP POST routes, and `DisplayServiceHelper` deferred brightness.
   - Add a `WITH_U8G2GL_INPUT` host compile/test check in `.github/workflows/ci.yml` + refresh `.github/workflows/ci.yml:200-201` stale comment; delete obsolete exemptions in `scripts/check_doc_cpp_samples.py:42-44`; clean stale `U8G2DisplayModule` comments in `include/` and unused `flipToggle` in `web/display/display.js:15`; fix stale `IGate` snippet in `docs/developer/sample-app-walkthrough.md:585-597`; update `docs/developer/adr/adr-u8g2gl-display-integration.md` and `CHANGELOG.md` concisely.

### Explicit Non-Goals
- **DO NOT** flash hardware or create git tags inside `PR-384` (we will tag `v1.0.2-dev.5`, rebuild, and run live `esp32s3nano` bench verification immediately after `PR-384` reaches `AUDIT_APPROVED`).
- **DO NOT** touch `PR-380..PR-383` branches/commits or unrelated legacy PA files.
- **DO NOT** regress `u8g2gl_scroll_label.cpp.o` or `u8g2_font_helvR08_tf` back into the firmware map (must stay `0 B`), and do NOT add duplicate `[env:*]` targets.

## 2. Architectural Requirements, Cross-PR Interfaces, & Required Skills/Tools

### Upstream Contracts (from `PR-383` @ `b43a81308d1315c5af24250a1c62476492621691`)
- Preserves all 6 `U8G2GLDisplayModule` interfaces, `IConfigurable` `"display"` schema v3 compatibility (adding `screensaverPolicy` with backward-compatible default so existing `/mod/display.json` loads cleanly), `DisplayServiceHelper::registerBrightnessRoute()` backward compatibility for `LVGLDisplay`, `WITH_U8G2GL_INPUT` zero-overhead parity when off, and `cblabs-org/u8g2gl#f1882b87f2130c83ea78afe9b7428ec49813d73a` pin (`runtime 0.29.8`, `schema 0.7`).
- Confirm `sample-app esp32dev_all_on` remains below 100% app-slot size ceiling after removing `-DU8G2_WITHOUT_UNICODE`.

### Required Skills, Tools, & Verification Floor
- **Required Skills:** `embedded-systems`, `framework-expert`, `pio-antigravity`.
- **PlatformIO Discipline:** Use `pio-antigravity` MCP tools (`pio_build`, `pio_test`, `pio_size_report`) — never raw `pio`/`esptool` CLI (`.agents/rules/04-mcp-tooling.md`).
- **Verification Floor (`charter.verification_floor`):**
  - `python3 scripts/check_newlib_printf.py && python3 scripts/doc_lint.py && python3 scripts/check_doc_cpp_samples.py && /usr/local/bin/python3 -m pytest scripts/tests/ && python3 scripts/run_web_tests.py && node /Users/mcneillm/Documents/Projects/U8G2GL/cli/dist/node/cli.js validate uidesign/ssd1322-256x64/u8g2gl && node /Users/mcneillm/Documents/Projects/U8G2GL/cli/dist/node/cli.js generate --check uidesign/ssd1322-256x64/u8g2gl && node /Users/mcneillm/Documents/Projects/U8G2GL/cli/dist/node/cli.js validate sample-app/uidesign/ssd1322-256x64/u8g2gl && node /Users/mcneillm/Documents/Projects/U8G2GL/cli/dist/node/cli.js generate --check sample-app/uidesign/ssd1322-256x64/u8g2gl`
  - Plus `pio_test` (`native`, `native_ha`), `test/render/` (`16/16` PBM frames), `esp32dev`/`esp32dev_ota`/`esp32s3nano`/`sample-app` (`esp32dev`, `esp32dev_all_on`)/`template-app` builds + map check confirming `u8g2gl_scroll_label.cpp.o` and `u8g2_font_helvR08_tf` remain `0 B`.

## 3. Implementation Plan & Work Order Breakdown

`PR-384` decomposes the 6 Charter goals into 6 strictly disjoint, single-writer Work Orders executed in dependency waves:

| Wave | WO | Complexity | Scope | Key Deliverables |
|---|---|---|---|---|
| 1 | `WO-384.1` | `standard` | `lib/DisplayServiceHelper/`, `test/test_unit/test_displayServiceHelper/` | Optional deferred `BrightnessCallback` on `registerBrightnessRoute()` preserving 1-arg backward compatibility + unit tests |
| 1 | `WO-384.2` | `standard` | `uidesign/ssd1322-256x64/u8g2gl/**`, `sample-app/uidesign/ssd1322-256x64/u8g2gl/**`, `test/render/{main.cpp,shim/WiFi.h}` | Zero-clipping vertical box heights (`helvB12_tr`≥17, `helvB10_tr`/`helvR10_tr`≥15, `helvR08_tr`≥11, `helvB14_tf`≥23; `screen_sys_configuring` uses `title_medium` 15 px so total=64 px), `screen_diagnostics` `dots` mode, deterministic regen, render harness `y=19..30` + `IPAddress::operator[]` |
| 2 | `WO-384.3` | `architect` | `modules/U8G2GLDisplay/*.{hpp,cpp}`, `modules/U8G2GLDisplay/screens/*.{hpp,cpp}` | Uniform `uint32_t` wrap/skew-safe timing, atomic `_activityResetPending`, `blankTimeout == 0` fix, `screensaverPolicy` end-to-end, deferred brightness wiring, `durationMs` auto-expiry, OTA failure text preservation, `u8g2gl_set_active_screen()` before `_drainPendingInput()`, bounded `AppConfiguringPayload` & fixed `PreconditionHealth` array, `_bootLogo` wiring, dead `_actionableGateName`/`DATA_SOURCE_HEALTH`/`vTaskDelay(1)` removal, revision-throttled `_syncStatusSnapshot()`, `DiagnosticsScreen` zero-heap octet IP + `_hasRefreshed` + hostname refresh, `U8G2GLCarouselEngine` lifecycle/overflow/`resume()` fixes, `U8G2GLDisplayWeb.cpp` & `U8G2GLDisplayMCP.cpp` split + stack `char[384]` `/status` |
| 3 | `WO-384.4` | `standard` | `sample-app/{platformio.ini,src/*,test/*}` | Remove `-DU8G2_WITHOUT_UNICODE` (real `°C`/`°F`), `WeatherModule` cached `std::atomic<bool> _hasApiKey` + synchronized config fields + updated `tick()` comment, `IWeatherDataProvider` buffer-filling `copyUnits`/`copyCondition`, `WeatherScreenController` zero-heap `tick()` + RAII destructor + `Mist`/`Fog`/`Haze`→`CLOUDS`, `main.cpp` `button.click` wake-and-swallow + suspension + `#ifndef WITH_U8G2GL_INPUT` guard |
| 3 | `WO-384.5` | `standard` | `test/test_helpers/*`, `test/test_unit/test_u8g2glDisplay/**`, `test/test_unit/test_mcpServer/{u8g2_native_stubs.c,test_native_u8g2_hooks.h,test_displayMcpTools.cpp}` | Deduplicate native U8g2 stubs into `test/test_helpers/`, update affected tests, add regression tests for clock-skew underflow, true 32-bit rollover non-expiration, `blankTimeout == 0`, `screensaverPolicy`, `durationMs`, OTA failure text, `_faultMode` input discard, pre-drain active-screen sync, HTTP POST routes, `_bootLogo`, `DiagnosticsScreen` `<1000ms` refresh |
| 4 | `WO-384.6` | `standard` | `modules/U8G2GLDisplay/README.md`, `scripts/check_doc_cpp_samples.py`, `.github/workflows/ci.yml`, `include/{interfaces/IBootReporter.hpp,types/BootBranding.h,utils/BufferStream.h}`, `web/display/display.js`, `docs/developer/{sample-app-walkthrough.md,adr/adr-u8g2gl-display-integration.md}`, `CHANGELOG.md` | Delete obsolete doc-sample exemptions, add CI `WITH_U8G2GL_INPUT` host compile/test check + refresh CI comment, clean stale `U8G2DisplayModule` comments & unused `flipToggle`, update `sample-app-walkthrough.md` `IPreconditionContributor` snippet, update README/ADR/CHANGELOG |

### Execution & Verification Strategy
- Run `pa-critic` pre-approval review on all 6 WOs, resolve findings, then lock via `pa_pr_approve_plan`.
- Execute WOs in dependency waves via `pa-engineer` (Model routing: `standard` → `flash`, `architect` → `inherit`).
- Tier 2 PA executes all PlatformIO MCP checks (`pio_test` `native`/`native_ha`, `pio_build` with `forceExecution: true` + `check_firmware_size.py` + `xtensa-esp32-elf-nm` `0 B` checks on `u8g2gl_scroll_label.cpp.o` and `u8g2_font_helvR08_tf`), `cmake --build tmp/render-build --target verify_all` (`16/16` PBM frames), host `-DWITH_U8G2GL_INPUT` test binary, and the full `charter.verification_floor`.
- Run Step 6A Cold-Firewall Audit (`pa-auditor`) and publish via `pa_pr_post_audit` until `AUDIT_APPROVED`.

## 4. Outcome & Session Log

- `2026-12-27`: Claimed `PR-384` on `feat/pr-384-u8g2gl-exemplar-fixes`, decomposed into `WO-384.1..WO-384.6`. `pa-critic` surfaced 4 blocking + 4 non-blocking items (including cold-boot `WeatherModule` `KeyManager` ordering and C++ `"\xC2\xB0C"` hex-escape overflow); all 8 findings addressed in WOs prior to plan lock.
- `2026-12-27`: Completed `WO-384.1` (`857ef9e5`), `WO-384.2` (`a8fc6569`), `WO-384.3` (`ba85d55e`), `WO-384.4` (`ea3ec9e7`), `WO-384.5` (`2132653e`), `WO-384.6` (`cab4bcc6`). All verification gates GREEN (`pio_test` `native` & `native_ha`, 7/7 host `-DWITH_U8G2GL_INPUT`, 8/8 firmware builds + `check_firmware_size.py` incl. `sample-app esp32dev_all_on` `98.7%` with Unicode enabled, `0` symbols for `u8g2gl_scroll_label`/`u8g2_font_helvR08_tf`/`u8g2gl_dispatch`, 16/16 PBM render frames, `check_newlib_printf` 0, `doc_lint` OK, `check_doc_cpp_samples` 47/40/0, 377 pytest, 111 web tests, `ruby -ryaml`, both `u8g2gl validate` & `generate --check`). Launching Step 6A Cold-Firewall Audit (`pa-auditor`).
