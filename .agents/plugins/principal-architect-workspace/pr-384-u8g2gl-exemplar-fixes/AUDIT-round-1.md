---
schema_version: 1
pr_id: PR-384
github_pr: null
audit_round: 1
head_sha: f86a985eeccef9efdaf757ce9d7e08f416260fb3
auditor_harness: antigravity
verdict: APPROVED
findings:
- id: NON-BLOCKING-1
  axis: invariants
  file_path: uidesign/ssd1322-256x64/u8g2gl/generated/ui.hpp
  line_range: L1-L5
  summary: 'Independent verification of u8g2gl generate --check flagged the ''// generator:
    0.47.23'' comment banner across generated files because the sibling /Users/mcneillm/Documents/Projects/U8G2GL
    repo advanced from 0.47.23 to 0.47.24 (commit 65b97334, touching only init-command/package
    metadata with zero codegen changes) after WO-384.2. Both u8g2gl validate checks
    pass with 0 errors and 0 warnings, and all PR-384 XML layout/property changes
    are verified present in the committed generated .cpp files.'
  remediation: 'Optional follow-up: re-run u8g2gl generate on uidesign/ssd1322-256x64/u8g2gl
    and sample-app/uidesign/ssd1322-256x64/u8g2gl on a future UI refresh if refreshing
    the generator header banner to 0.47.24.'
- id: NON-BLOCKING-2
  axis: edge_cases
  file_path: modules/U8G2GLDisplay/U8G2GLDisplay.hpp
  line_range: L408-L413
  summary: U8G2GLDisplayModule::_statusDirty is initialized to true, cleared by _syncStatusSnapshot()
    (invoked in the constructor), and never set back to true because all direct setters
    invoke _syncStatusSnapshot() immediately.
  remediation: 'Optional cleanup: remove the unused _statusDirty member or have direct
    setters set _statusDirty = true instead of calling _syncStatusSnapshot() directly.'
- id: NON-BLOCKING-3
  axis: edge_cases
  file_path: modules/U8G2GLDisplay/U8G2GLScreensaverController.cpp
  line_range: L72-L75
  summary: U8G2GLScreensaverController::setPolicy(U8G2GLScreensaverPolicy::DimOnly)
    updates _policy and bumps _revision without requesting wake when the panel is
    already blanked, unlike setEnabled(false) which sets _wakeRequested.
  remediation: 'Optional UX polish: if switching from FullSleep to DimOnly while already
    blanked should immediately restore the dimmed bouncing clock, wake from blanking
    in setPolicy() or document that policy changes apply on the next inactivity cycle.'
- id: NON-BLOCKING-4
  axis: spec_alignment
  file_path: docs/developer/sample-app-walkthrough.md
  line_range: L638-L642
  summary: Walkthrough text states _hasApiKey is updated whenever POST /api/weather/config
    'stores or clears the key', whereas POST /api/weather/config only writes non-empty
    keys (key deletion occurs via KeyManager and refreshes via GET /api/weather/config
    or fetchUpdate()).
  remediation: 'Optional doc polish: rephrase ''stores or clears the key'' to ''stores
    a new key (and refreshed on GET /api/weather/config or fetchUpdate())''.'
---

<!-- pa:audit pr_id=PR-384 round=1 head_sha=f86a985eeccef9efdaf757ce9d7e08f416260fb3 verdict=APPROVED blocking=0 major=4 minor=0 -->

**Audit Verdict:** APPROVED (0 blocking, 4 non-blocking)

# Cold-Firewall Audit — PR-384 (Round 1)

- **Branch:** `feat/pr-384-u8g2gl-exemplar-fixes`
- **Base Branch:** `feat/pr-383-u8g2gl-flash-quick-wins` (`b43a81308d1315c5af24250a1c62476492621691`)
- **Audited HEAD:** `f86a985eeccef9efdaf757ce9d7e08f416260fb3`
- **Verdict:** **APPROVED** (0 blocking, 4 non-blocking)


## 1. Five-Axis Audit Summary

1. **Spec Alignment (`spec_alignment`) — PASS (1 non-blocking note)**
   - **P0 Timing & Screensaver Policy:** Converted monotonic ms timestamps/intervals across `U8G2GLScreensaverController`, `U8G2GLCarouselEngine`, `U8G2GLDisplay`, `SystemScreens`, and `DiagnosticsScreen` to 32-bit `uint32_t` using wrap/skew-safe `u8g2glElapsedMs()`. Latched `_lastActivityMs = currentMs` atomically via `_activityResetPending{true}`, threaded `now` into `_drainPendingEvents(now)`, fixed `blankTimeout == 0` ("Never") so blanking never engages, and wired `screensaverPolicy` (`"DimOnly"` | `"FullSleep"`) across config schema v3 (default `"FullSleep"`), `/api/display/status`, `/api/display/sleep`, and MCP `display_status`/`display_control`.
   - **P0 Thread-Safe Brightness Route:** Added backward-compatible optional `BrightnessCallback` to `DisplayServiceHelper::registerBrightnessRoute()`, wired in `U8G2GLDisplayWeb.cpp` to enqueue `PendingControlCommand{hasBrightness=true, persist=true}` onto the main-loop control queue so U8g2 SPI and LittleFS config saves never run on the 8 KiB `httpd` task.
   - **P0/P1 `sample-app` Weather & Button Fixes:** Removed `-DU8G2_WITHOUT_UNICODE` from `sample-app/platformio.ini` (`esp32dev`/`esp32dev_all_on` and `esp32s3nano`), emitted safe UTF-8 degree literals (`"\xC2\xB0" "C"` / `"\xC2\xB0" "F"`), added cold-boot-safe lazy one-shot `_apiKeyLoaded`/`_hasApiKey` caching and `_dataMutex` synchronization in `WeatherModule`, added zero-heap `copyUnits()`/`copyCondition()` on `IWeatherDataProvider` with RAII unsubscribe and `Mist`/`Fog`/`Haze` → `UI_WEATHER_ICON_CLOUDS` in `WeatherScreenController`, and hardened `sample-app/src/main.cpp` `button.click` (wake-and-swallow, suspension check, `uint32_t` millis cast, `#ifndef WITH_U8G2GL_INPUT` guard).
   - **P1 XML Glyph-Box Geometry & Diagnostics:** Fixed vertical box heights across both root and `sample-app` SSD1322 XML designs (`helvB12_tr`≥17, `helvB10_tr`/`helvR10_tr`≥15, `helvR08_tr`≥11, `helvB14_tf`≥23; `screen_sys_configuring` uses `title_medium` 15 px totaling 64 px), switched `screen_diagnostics.xml` to `long_mode="dots"`, updated `test/render/main.cpp` (`y=19..30`) and `test/render/shim/WiFi.h` (`IPAddress::operator[]`), and eliminated Arduino `String` IP formatting while fixing `< 1000 ms` initial refresh and `diag_hostname` refresh in `DiagnosticsScreen.cpp`.
   - **P1/P2 Exemplar Refactoring:** Split `U8G2GLDisplayWeb.cpp` and `U8G2GLDisplayMCP.cpp` out of `U8G2GLDisplay.cpp`, extracted shared `parseJsonBody()` and clamping helpers, serialized `/api/display/status` into a stack `char[512]` buffer, honored `DisplayMessagePayload::durationMs` expiry, preserved OTA failure status text, synced `u8g2gl_set_active_screen()` before `_drainPendingInput()`, copied `AppConfiguringPayload` strings into bounded `char[]` buffers, wired `_bootLogo` XBM source/coords, removed dead `_actionableGateName`/`DATA_SOURCE_HEALTH`/`vTaskDelay(1)`, replaced `_pendingPreconditionUpdates` with a bounded coalescing `std::array`, throttled `_syncStatusSnapshot()` via revision tracking, and fixed `U8G2GLCarouselEngine` `onDeactivate()`/`onActivate()`, overflow-safe `(heldMs - _intervalMs) <= _maxHoldMs`, and `resume()` timer latching.
   - **P2/P3 Hygiene, CI, & Docs:** Deduplicated native U8g2 stubs into `test/test_helpers/`, added `WITH_U8G2GL_INPUT` host compile/test job in `.github/workflows/ci.yml`, removed obsolete exemptions in `scripts/check_doc_cpp_samples.py`, cleaned stale comments in `include/` and unused `flipToggle` in `web/display/display.js`, and updated `sample-app-walkthrough.md`, `modules/U8G2GLDisplay/README.md`, ADR, and `CHANGELOG.md`.

2. **Invariants (`invariants`) — PASS (1 non-blocking env note)**
   - **Link-time `0 B` invariants verified via `xtensa-esp32-elf-nm` and `xtensa-esp32s3-elf-nm`:** `0` symbols for `u8g2gl_scroll_label`, `u8g2_font_helvR08_tf`, and `u8g2gl_dispatch` across all 6 built firmware ELFs (`root` `esp32dev`, `esp32dev_ota`, `esp32s3nano`; `sample-app` `esp32dev`, `esp32dev_all_on`, `esp32s3nano`).
   - **Firmware size gates (`scripts/check_firmware_size.py`):** All targets pass (`root esp32dev` `88.4%`, `root esp32dev_ota` `94.6%`, `sample-app esp32dev_all_on` `1,551,984 / 1,572,864 B` = `98.7%` / `20.4 KB` free `< 100%` with Unicode enabled, `root esp32s3nano` `33.9%`, `sample-app esp32s3nano` `35.7%`).
   - **ArduinoJson v7 stack `char[N]` safety:** Confirmed directly against `.pio/libdeps/native/ArduinoJson/src/ArduinoJson/Strings/Adapters/RamString.hpp` that all `static_cast<const char*>(...)` casts in `U8G2GLDisplayWeb.cpp`, `U8G2GLDisplayMCP.cpp`, and `WeatherModule.cpp` route through `StringAdapter<TChar*>` (`isStatic = false`, `strlen`-bounded copy) rather than `StringAdapter<const char (&)[N]>` (dangling static pointer / NUL-padding).
   - **Newlib-nano printf safety:** `scripts/check_newlib_printf.py` reports `0 violations`.
   - **`NON-BLOCKING-1`:** External sibling U8G2GL CLI repo advanced from `0.47.23` to `0.47.24` (`65b97334`, package/init metadata only) after `WO-384.2`.

3. **Edge Cases (`edge_cases`) — PASS (2 non-blocking notes)**
   - Backward clock skew, 32-bit `millis()` rollover non-expiration and expiration, `blankTimeout == 0`, `DimOnly` vs `FullSleep`, `maxHoldMs` near `UINT32_MAX - interval`, `nullptr`/zero-len/truncation guards, control & precondition queue overflow drops, fault-mode input discard, mutable `APP_CONFIGURING` stack buffers, and HTTP 400 validation are all handled safely.

4. **Test Quality (`test_quality`) — PASS**
   - Comprehensive, non-vacuous regression tests added across `test_displayServiceHelper.cpp`, `test_carousel_and_events.cpp`, `test_config.cpp`, `test_diagnostics.cpp`, `test_lifecycle.cpp`, `test_u8g2gl_input.cpp`, `test_displayMcpTools.cpp`, and `sample-app/test/test_unit/test_weather/test_main.cpp`.

5. **Scope Hygiene (`scope_hygiene`) — PASS**
   - All 103 changed files in `b43a8130..f86a985e` fall strictly within `charter.allowed_modules` plus `pr-384-u8g2gl-exemplar-fixes/`; zero personal/internal identifiers outside `.agents/`; unrelated dirty legacy PA files untouched.


## 2. Independent Verification Evidence

- Scope hygiene check (`b43a8130..f86a985e`): `103` files changed, `0` violations against `charter.allowed_modules`.
- `ruby -ryaml` on `.github/workflows/ci.yml`: valid YAML.
- `python3 scripts/check_newlib_printf.py`: `OK (0 violations)`.
- `python3 scripts/doc_lint.py`: exit `0`.
- `python3 scripts/check_doc_cpp_samples.py`: `39 files, 220 blocks, 47 contracts PASSED, 40 samples PASSED, 133 SKIPPED, 0 FAILED`.
- `/usr/local/bin/python3 -m pytest scripts/tests/`: `377 passed in 2.20s`.
- `python3 scripts/run_web_tests.py`: `111 passed`.
- `u8g2gl validate` on root and `sample-app` UI projects: `0 errors, 0 warnings` (both); `generate --check` flagged only external sibling CLI `0.47.23` → `0.47.24` banner bump (`NON-BLOCKING-1`).
- `xtensa-esp32-elf-nm` / `xtensa-esp32s3-elf-nm` across all 6 built ELFs: `0` matches for `u8g2gl_scroll_label|u8g2_font_helvR08_tf|u8g2gl_dispatch`.
- `scripts/check_firmware_size.py` across 5 targets: all within gate ceilings (`esp32dev_all_on` `98.7%` `< 100%`).
- `tmp/render-out/summary.json`: `16/16` deterministic PBM frames, `ascii_pipe_check` `glyph_present=true`, `sep_lit_pixels=10`, `pipe_added_pixels=10`.
- Identifier hygiene scan outside `.agents/`: `0` matches.
