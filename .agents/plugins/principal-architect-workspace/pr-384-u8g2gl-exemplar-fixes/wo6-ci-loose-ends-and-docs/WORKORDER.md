---
schema_version: 1
wo_id: WO-384.6
pr_id: PR-384
title: CI WITH_U8G2GL_INPUT host check, loose-end cleanups, and docs/ADR/CHANGELOG
  updates
complexity: standard
depends_on:
- WO-384.5
status: COMPLETED
allowed_files:
- modules/U8G2GLDisplay/README.md
- scripts/check_doc_cpp_samples.py
- .github/workflows/ci.yml
- include/interfaces/IBootReporter.hpp
- include/types/BootBranding.h
- include/utils/BufferStream.h
- web/display/display.js
- docs/developer/sample-app-walkthrough.md
- docs/developer/adr/adr-u8g2gl-display-integration.md
- CHANGELOG.md
forbidden_files: []
required_skills:
- framework-expert
verification_command: ruby -ryaml -e "YAML.load_file('.github/workflows/ci.yml')"
  && python3 scripts/check_newlib_printf.py && python3 scripts/doc_lint.py && python3
  scripts/check_doc_cpp_samples.py && /usr/local/bin/python3 -m pytest scripts/tests/
  && python3 scripts/run_web_tests.py
max_attempts: 5
max_structural_failures: 2
spec_hash: 088a92a0b27caf53fbe6482f716b356660729e02d377552e7df5acad3a85ff68
completion: null
---

# WO-384.6 — CI WITH_U8G2GL_INPUT host check, loose-end cleanups, and docs/ADR/CHANGELOG updates

## 1. Role & Objective

Complete the remaining CI, loose-end, and documentation items in `PR-384` Charter Goal 6:
1. Delete the two obsolete legacy U8G2Display exemptions in `scripts/check_doc_cpp_samples.py`.
2. Add a `WITH_U8G2GL_INPUT` host compile & test step to `.github/workflows/ci.yml` (`native-tests` job) and refresh the stale `esp32dev_all_on` comment in `.github/workflows/ci.yml:200-201`.
3. Clean stale `U8G2DisplayModule`/`U8G2BootLogo` comments in `include/interfaces/IBootReporter.hpp`, `include/types/BootBranding.h`, and `include/utils/BufferStream.h`, and remove unused `var flipToggle;` in `web/display/display.js`.
4. Fix the stale `IGate` snippet (`getGateName`/`isSatisfied`/`getHelpText`) in `docs/developer/sample-app-walkthrough.md:585-597` to match `IPreconditionContributor::registerPreconditions()`.
5. Concisely update `modules/U8G2GLDisplay/README.md`, `docs/developer/adr/adr-u8g2gl-display-integration.md`, and `CHANGELOG.md` for `PR-384` (note: Tier 2 PA will fill/confirm exact final measured firmware size numbers if needed after full matrix build).

## 2. Strict Boundary Box & Constraints

- **Allowed files:** ONLY the 10 files listed in `allowed_files`.
- **Forbidden:** Do NOT edit any C++ source files, `platformio.ini`, `docs/design_specification.md` (protected), or any file outside `allowed_files`. Do NOT invoke raw `pio`/`esptool` CLI commands (Rule 04).
- **Host pytest rule:** Use `/usr/local/bin/python3 -m pytest scripts/tests/` (bare `pytest` has a broken Python 3.14 shebang on this host).
- **YAML validation:** Validate `.github/workflows/ci.yml` with `ruby -ryaml -e "YAML.load_file('.github/workflows/ci.yml')"`.

## 3. Line-Item Instructions

1. **`scripts/check_doc_cpp_samples.py`:**
   - Remove the two obsolete entries in `KNOWN_SPEC_EXEMPTIONS` (lines 41-44):
     - `("docs/developer/custom-branding.md", 178)`
     - `("docs/developer/sample-app-walkthrough.md", 602)`
   - Leave the two protected `docs/design_specification.md` exemptions untouched.

2. **`.github/workflows/ci.yml`:**
   - In the `native-tests` job (after `Run native unit tests` so `.pio/libdeps/native/` and `~/.platformio/packages/tool-googletest` or PlatformIO's googletest are populated — check where googletest lives in `.pio/libdeps/native/` or compile with `g++` against `.pio/libdeps/native/googletest` / `libgtest`!):
     - Add a step `Run WITH_U8G2GL_INPUT host unit tests` that locates `googletest` cleanly (checking `.pio/libdeps/native/googletest` and `~/.platformio/packages/framework-googletest*` or `find .pio -path '*/googletest/googletest/src/gtest-all.cc'`), compiles `test/test_helpers/u8g2_native_stubs.c` with `gcc -c` (C compiler, NOT `g++ -std=c++17`), compiles and links `U8G2GLDisplay.cpp`, `U8G2GLDisplayWeb.cpp`, `U8G2GLDisplayMCP.cpp`, `U8G2GLCarouselEngine.cpp`, `U8G2GLScreensaverController.cpp`, `screens/*.cpp`, `uidesign/ssd1322-256x64/u8g2gl/generated/*.cpp`, `.pio/libdeps/native/u8g2gl/src/**/*.cpp` (excluding `/editor/`), `modules/EventBus/EventBus.cpp`, `test/test_unit/test_u8g2glDisplay/test_u8g2gl_input.cpp`, `test/test_unit/test_u8g2glDisplay/test_main.cpp`, and `gtest-all.cc` with `g++ -std=c++17 -pthread -DUNIT_TEST -DARDUINO=100 -DWITH_DISPLAY_U8G2GL -DWITH_U8G2GL_INPUT -DWITH_OTA -DBUILD_VERSION="\"0.0.0-native\"" -DBOARD_ID="\"native\"" -DBOARD_HEADER="\"hardware/native/board.h\"" -DU8G2_WITHOUT_FONT_ROTATION -DU8G2_WITHOUT_UNICODE`, and runs the compiled binary!
     - IMPORTANT: Test the exact shell command locally on this machine (into `tmp/ci-input-test` and clean up `tmp/ci-input-test`) so you are 100% sure it compiles and passes all `U8G2GLInputTest.*` tests with zero errors!
   - Refresh the stale comment at lines 200-201 (`"sample-app: 98.9%, 16.2 KB free"`) to reflect the post-`PR-383`/`PR-384` `WARN` ceiling (`~98.4%`–`99%` on 1.5 MiB slots).

3. **`include/interfaces/IBootReporter.hpp`, `include/types/BootBranding.h`, `include/utils/BufferStream.h`:**
   - Replace stale `U8G2DisplayModule` comments with `U8G2GLDisplayModule` (and `U8G2BootLogo` → `U8G2GLBootLogo` in `BootBranding.h`). Comments only — zero functional code changes!

4. **`web/display/display.js`:**
   - Remove unused `var flipToggle;` (line 15). Verify `python3 scripts/run_web_tests.py` passes cleanly.

5. **`docs/developer/sample-app-walkthrough.md`:**
   - Replace the stale `IGate` snippet (`getGateName()`, `isSatisfied()`, `getHelpText()`) around lines 582-605 in section `6.5 — Boot Gating (IPreconditionContributor)` with the actual `WeatherModule::registerPreconditions(IPreconditionRegistry& reg)` implementation (using `no-compile` or real compilable C++ verified via `python3 scripts/check_doc_cpp_samples.py`) and update the prose underneath to reference `registerPreconditions()`, `Cause::NotConfigured`, and the cached `_hasApiKey` atomic check.

6. **`modules/U8G2GLDisplay/README.md`, `docs/developer/adr/adr-u8g2gl-display-integration.md`, and `CHANGELOG.md`:**
   - `modules/U8G2GLDisplay/README.md`: remove `DATA_SOURCE_HEALTH` from the subscribed topics bullet (line 293), note `screensaverPolicy` in config/REST/MCP, note `durationMs` on `DisplayMessagePayload`, and note the `U8G2GLDisplayWeb.cpp`/`U8G2GLDisplayMCP.cpp` split and deferred brightness callback.
   - `docs/developer/adr/adr-u8g2gl-display-integration.md`: add a concise `### 9. Hardware Correctness & Exemplar Pass (PR-384)` section and mark resolved follow-up bullets (deferred brightness route, doc-sample exemptions, CI comment, `IBootReporter` comment, `IWeatherDataProvider` buffer overloads, native U8g2 stub dedup, HTTP POST route tests, and `WITH_U8G2GL_INPUT` CI step) as completed in `PR-384`.
   - `CHANGELOG.md`: add concise `[Unreleased]` `Fixed` / `Changed` bullets summarizing the `PR-384` hardware timing/SPI/Unicode/XML/exemplar fixes.

## 4. Verification, Cryptographic Receipt & Issue Surfacing

1. Run the `verification_command` and verify exit code `0`.
2. Also locally execute the exact `WITH_U8G2GL_INPUT` host compile+run step added to `.github/workflows/ci.yml` (building into `tmp/` and removing the temp binary afterward) and verify all tests pass!
3. Stage and commit ONLY files in `allowed_files`.
4. Run `pa_wo_verify(wo_id: "WO-384.6", path: "/Users/mcneillm/Documents/Projects/esp32-app-foundation")` and complete Part II of `WORKORDER.md`.
5. Send a concise completion message back to the Tier 2 PA via `send_message`.

## Completion Report
<!-- Written by the Tier 3 Worker at task completion -->

### Summary of Changes
- **`scripts/check_doc_cpp_samples.py`:** Removed the two obsolete legacy `U8G2Display` exemptions (`("docs/developer/custom-branding.md", 178)` and `("docs/developer/sample-app-walkthrough.md", 602)`), preserving the two protected `docs/design_specification.md` exemptions.
- **`.github/workflows/ci.yml`:**
  - Added `Run WITH_U8G2GL_INPUT host unit tests` step to `native-tests` using `gcc -c` for `test/test_helpers/u8g2_native_stubs.c` and `g++ -std=c++17 -pthread` with `-DWITH_U8G2GL_INPUT` + `gtest-all.cc`, executing `test_u8g2gl_input` inside `tmp/ci-input-test` with automatic cleanup.
  - Refreshed the stale `esp32dev_all_on` comment at lines 200–201 to `sample-app: 98.7%, 20.4 KiB free with Unicode enabled`.
- **Header & Web Loose-End Cleanups:**
  - Replaced stale `U8G2DisplayModule` comments with `U8G2GLDisplayModule` in `include/interfaces/IBootReporter.hpp`, `include/types/BootBranding.h` (including `U8G2BootLogo` → `U8G2GLBootLogo`), and `include/utils/BufferStream.h`.
  - Removed unused `var flipToggle;` in `web/display/display.js`.
- **Documentation, ADR, & Changelog Sync:**
  - `docs/developer/sample-app-walkthrough.md`: Replaced stale `IGate` snippet (`getGateName`/`isSatisfied`/`getHelpText`) in §6.5 with `WeatherModule::registerPreconditions(IPreconditionRegistry&)` and updated prose to explain `Cause::NotConfigured`, `Cause::Indeterminate`, and cached `std::atomic<bool> _hasApiKey`.
  - `modules/U8G2GLDisplay/README.md`: Removed `DATA_SOURCE_HEALTH` from subscribed topics, documented `screensaverPolicy` across config schema v3/REST/MCP, `uint32_t` timeout types + `blankTimeout == 0`, `DisplayMessagePayload::durationMs`, `U8G2GLDisplayWeb.cpp`/`U8G2GLDisplayMCP.cpp` split, deferred brightness callback, CI `WITH_U8G2GL_INPUT` coverage, and `PR-384` measured firmware footprints.
  - `docs/developer/adr/adr-u8g2gl-display-integration.md`: Added `### 9. Hardware Correctness & Exemplar Pass (PR-384)`, `### Measured Footprint (PR-384 Final)` table with exact PA-measured sizes, and marked all 8 resolved follow-up items as completed in `PR-384`.
  - `CHANGELOG.md`: Added `[Unreleased]` `Changed`, `Fixed`, and `Performance` entries summarizing `PR-384` fixes and measured footprints, and updated `Release Gates & Follow-Ups`.

### Verification Results
- **`verification_command`:** **PASSED (exit code 0)**
  - `ruby -ryaml -e "YAML.load_file('.github/workflows/ci.yml')"`: OK
  - `python3 scripts/check_newlib_printf.py`: `OK (0 violations)`
  - `python3 scripts/doc_lint.py`: OK
  - `python3 scripts/check_doc_cpp_samples.py`: `47 contracts PASSED, 40 samples PASSED, 133 SKIPPED, 0 FAILED`
  - `/usr/local/bin/python3 -m pytest scripts/tests/`: `377 passed in 2.21s`
  - `python3 scripts/run_web_tests.py`: `111 passed`
- **Exact CI `Run WITH_U8G2GL_INPUT host unit tests` step (extracted from `.github/workflows/ci.yml` and executed via `bash -euo pipefail`):** **PASSED (7/7 `U8G2GLInputTest.*` passed, `tmp/ci-input-test` cleaned up)**.
- **Implementation Commit (10 files strictly within `allowed_files`):** `cab4bcc6058fc154f6cb6070566a07f31d5c4385` (`chore(ci,docs): add WITH_U8G2GL_INPUT host check, clean loose ends, and sync PR-384 docs`, `PA-WorkOrder: WO-384.6`).
- **`pa wo verify WO-384.6`:** Reported only pre-existing unrelated dirty/untracked legacy PA workspace files and `.memory/**`; zero `WO-384.6` files were flagged; unrelated dirty files were left untouched.
