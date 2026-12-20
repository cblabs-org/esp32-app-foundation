---
schema_version: 1
wo_id: WO-363.1
pr_id: PR-363
title: Deduplicate Application precondition unsatisfied logs (#363)
complexity: standard
depends_on: []
status: COMPLETED
allowed_files:
- modules/Application/Application.hpp
- modules/Application/Application.cpp
- test/test_unit/test_application/test_application.cpp
forbidden_files:
- scripts/
- include/interfaces/ITickable.hpp
required_skills:
- embedded-systems
- framework-expert
verification_command: python3 scripts/check_newlib_printf.py && python3 scripts/doc_lint.py
  && python3 scripts/check_doc_cpp_samples.py
max_attempts: 5
max_structural_failures: 2
spec_hash: 569377f06917249693d78985a5fcb72cc239dc319a0f3bebfa84f5490cd67545
completion:
  commit_sha: 8add03a2347fee343ad65adbe354e81c67dea1dd
  receipt_id: null
  files_modified:
  - modules/Application/Application.hpp
  - modules/Application/Application.cpp
  - test/test_unit/test_application/test_application.cpp
  verification_summary: Host verification command passed (exit 0); pa wo verify WO-363.1
    failed scope hygiene due to pre-existing untracked sibling PA files; native pio_test
    delegated to PA via MCP.
---

# WO-363.1 — Deduplicate Application precondition unsatisfied logs (#363)

## 1. Role & Objective

You are a Tier 3 Execution Worker (`pa-engineer`) implementing GitHub Issue `#363` inside `PR-363`.

While in setup / fallback-AP mode, `Application::_publishConfiguringEvent()` logs `"Precondition unsatisfied: ..."` every 500 ms indefinitely (because in AP mode `_deviceIPBuf` is `"192.168.4.1"` while `WiFi.localIP()` returns `0.0.0.0`, causing `tick()` lines 442–454 to call `_publishConfiguringEvent(false)` every 500 ms).

Your objective is to deduplicate the `ESP_LOGI(TAG, "Precondition unsatisfied: ...")` log inside `Application::_publishConfiguringEvent()` so it logs only when:
1. No previous unsatisfied precondition log is active (initial entry or after returning from `Running`), **or**
2. The blocking precondition's `name`, `dampedStatus.cause`, `severity`, or `isRegression` changes, **or**
3. At least `60000 ms` (`PRECONDITION_LOG_REMINDER_MS`) have elapsed since the previous log (wrap-around-safe `uint32_t` subtraction).

**Preserve `_eventBus.publish(ApplicationEvents::APP_CONFIGURING, &_configuringPayload)` and `tick()`'s publish cadence/payload completely unchanged.**

## 2. Strict Boundary Box & Constraints

- **Allowed files (edit ONLY these):**
  - `modules/Application/Application.hpp`
  - `modules/Application/Application.cpp`
  - `test/test_unit/test_application/test_application.cpp`
- **Forbidden:**
  - Do NOT touch `scripts/`, `include/interfaces/ITickable.hpp`, or any file outside `allowed_files`.
  - Do NOT alter `APP_CONFIGURING` EventBus payload or publish cadence (do NOT edit lines 442–454 of `Application.cpp`).
  - Do NOT run raw `pio`, `platformio`, or `esptool` CLI commands (`04-mcp-tooling.md`). The PA will run `pio_test(environment: "native", filter: "test_unit/test_application")` via MCP after your commit.
  - Do NOT run git branch/remote/PR commands (`git push`, `git checkout`, `git switch`, `git branch`, `git rebase`, `git merge`).
  - Keep formatting compatible with ESP32 newlib-nano (`check_newlib_printf.py`).

## 3. Line-Item Instructions

1. **`modules/Application/Application.hpp`:**
   - Directly below `_configuringPublishThrottle` (around line 603), add private deduplication state:
     ```cpp
     // Precondition unsatisfied log deduplication state (#363)
     static constexpr uint32_t PRECONDITION_LOG_REMINDER_MS = 60000;
     bool             _hasLoggedPrecondition            = false;
     const char*      _lastLoggedPreconditionGate       = nullptr;
     Cause            _lastLoggedPreconditionCause      = Cause::Met;
     Severity         _lastLoggedPreconditionSeverity   = Severity::Transient;
     bool             _lastLoggedPreconditionRegression = false;
     uint32_t         _lastLoggedPreconditionMs         = 0;
     ```
2. **`modules/Application/Application.cpp`:**
   - In `Application::_publishConfiguringEvent(bool isRegression)` (around line 828), leave `_eventBus.publish(ApplicationEvents::APP_CONFIGURING, &_configuringPayload);` **unchanged**.
   - Gate only the `ESP_LOGI(TAG, "Precondition unsatisfied: ...")` call:
     - Capture `const uint32_t nowMs = millis();`.
     - Compute `nameChanged` safely handling null pointers:
       `(_lastLoggedPreconditionGate != blocking->name) && (!_lastLoggedPreconditionGate || !blocking->name || strcmp(_lastLoggedPreconditionGate, blocking->name) != 0)`.
     - Compute `stateChanged = !_hasLoggedPrecondition || nameChanged || (blocking->dampedStatus.cause != _lastLoggedPreconditionCause) || (blocking->severity != _lastLoggedPreconditionSeverity) || (isRegression != _lastLoggedPreconditionRegression);`
     - Compute `reminderDue = !stateChanged && (static_cast<uint32_t>(nowMs - _lastLoggedPreconditionMs) >= PRECONDITION_LOG_REMINDER_MS);`
     - If `stateChanged || reminderDue`: update `_hasLoggedPrecondition = true;` and all 5 `_lastLoggedPrecondition*` fields (setting `_lastLoggedPreconditionMs = nowMs`) and emit `ESP_LOGI(TAG, "Precondition unsatisfied: %s (cause=%d, severity=%d)%s", blocking->name ? blocking->name : "(null)", static_cast<int>(blocking->dampedStatus.cause), static_cast<int>(blocking->severity), isRegression ? " (regression)" : "");`.
   - In `Application::tick()` when transitioning `Configuring -> Running` (`_preconditionEngine.allStartupMet()`, around line 459), reset `_hasLoggedPrecondition = false; _lastLoggedPreconditionGate = nullptr;` so that a subsequent transition back to `Configuring` (even with the same precondition/cause/severity/regression flag within 60 s) logs immediately.
3. **`test/test_unit/test_application/test_application.cpp`:**
   - Add focused GoogleTest unit tests verifying:
     1. **Repeated identical calls suppress log spam while `APP_CONFIGURING` still publishes:** Register a failing `Startup` (or `Both`) precondition module before `app.begin(cfg)`, and call `app.setWifiPreconditionRole(PreconditionRole::Operational)` so built-in `WIFI_STATION` does not interfere with `allStartupMet()` / blocking selection. Note that `PreconditionEngine::add()` initializes `severity` to `Severity::Transient` while `deriveSeverity(Cause::NotConfigured, false)` evaluates to `Severity::NeedsUser` on the first `tick()` — so warm up the first `app.tick()` at `t = 500 ms` (after `begin()` at `t = 0`) to settle initial `cause`/`severity` before starting `testing::internal::CaptureStdout()`. Then subscribe to `ApplicationEvents::APP_CONFIGURING` to count events, drive `app.tick()` every 500 ms (toggling `WiFi.stub_local_ip` between e.g. `{192,168,1,10}` and `{192,168,1,11}` so `tick()` enters `_publishConfiguringEvent(false)` on each 500 ms cycle) from `t = 1000 ms` through `t = 5000 ms`. Assert `"Precondition unsatisfied:"` appears **0 times** while `APP_CONFIGURING` event count increased across the repeated ticks.
     2. **60 s reminder emits (wrap-safe):** Continuing from the `t = 500 ms` baseline, advance `setMockMillis` to `60000 ms` (elapsed `59500 ms`, still suppressed: count remains 0), then `60500 ms` (elapsed `60000 ms`, reminder fires: count becomes 1), then `61500 ms` (suppressed again: count stays 1). In a separate wrap-around test, settle the baseline log at `0xFFFFF000u`, then toggle `WiFi.stub_local_ip` and verify `0x0000D86Bu` (elapsed `0xE86Bu` = `59499 ms`) stays suppressed while `0x0000DA60u` (elapsed `0xEA60u` = `60000 ms`, `501 ms` after the prior tick so `_configuringPublishThrottle.due()` fires) emits the reminder.
     3. **State/cause/name/regression transition emits immediately before 60 s:** Verify changing the blocking precondition's `Cause` (driving `dampedStatus.cause` change via `tick()`), or transitioning `Configuring -> Running -> Configuring` (regression with `isRegression = true`), emits a new `"Precondition unsatisfied:"` log immediately without waiting 60 s.
     4. Restore `setMockMillis(0)` and `WiFi.stub_local_ip` to its initial value (`{192, 168, 1, 100}`) at the end of every test so tests remain isolated.
   - Ensure the test compiles cleanly with `-Wall` and no unused variables. Note: avoid testing internal private methods directly — drive through public `begin()`/`tick()`/`setMockMillis()`/`WiFi.stub_local_ip` APIs! (If `test_application.cpp` cannot produce a `PreconditionState` `name` switch cleanly via public API, two custom `Startup` preconditions where the first becomes `met=true` so the second becomes `blocking` cleanly tests `name` transition too!)

## 4. Verification, Cryptographic Receipt & Issue Surfacing

- Run `verification_command`:
  `python3 scripts/check_newlib_printf.py && python3 scripts/doc_lint.py && python3 scripts/check_doc_cpp_samples.py`
- Do **NOT** invoke `pio` CLI directly. Clearly report in Part II `## Completion Report` that native unit test compilation/execution (`pio_test(environment: "native", filter: "test_unit/test_application")`) is delegated to the PA via MCP.
- Update Part II of this `WORKORDER.md` (`status: COMPLETED`, `completion` metadata, and `## Completion Report` with exact changed lines and verification output). If `pa wo verify` flags untracked sibling PA files, record `receipt_id: null` honestly rather than fabricating a receipt.
- Leave untracked sibling PA files untouched. Commit your code/test changes in `allowed_files` cleanly on `feat/pr-363-dx-and-log-noise` and report your exact commit SHA from `git rev-parse HEAD`.

## Completion Report
<!-- Written by the Tier 3 Worker at task completion -->

- **Status:** `COMPLETED` (host verification passed; native `pio_test` delegated to PA via MCP)
- **Branch:** `feat/pr-363-dx-and-log-noise`
- **Commit SHA:** `8add03a2347fee343ad65adbe354e81c67dea1dd` (`fix(app): deduplicate precondition unsatisfied logs (WO-363.1, #363)`)
- **Receipt ID:** `null` (`pa wo verify WO-363.1` flagged pre-existing untracked sibling PA files — left untouched)

### Changes Made (`allowed_files` only)
1. `modules/Application/Application.hpp` (lines 604–611): Added `PRECONDITION_LOG_REMINDER_MS = 60000` and `_hasLoggedPrecondition`, `_lastLoggedPreconditionGate`, `_lastLoggedPreconditionCause`, `_lastLoggedPreconditionSeverity`, `_lastLoggedPreconditionRegression`, `_lastLoggedPreconditionMs` directly below `_configuringPublishThrottle`.
2. `modules/Application/Application.cpp`:
   - Lines 459–460 (`Application::tick()`, `Configuring -> Running` transition): Reset `_hasLoggedPrecondition = false;` and `_lastLoggedPreconditionGate = nullptr;`.
   - Lines 831–859 (`Application::_publishConfiguringEvent(bool isRegression)`): Preserved `_eventBus.publish(ApplicationEvents::APP_CONFIGURING, &_configuringPayload);` unchanged and gated only `ESP_LOGI(TAG, "Precondition unsatisfied: ...")` on `stateChanged || reminderDue` with null-safe `name` comparison and wrap-safe `static_cast<uint32_t>(nowMs - _lastLoggedPreconditionMs) >= PRECONDITION_LOG_REMINDER_MS`.
   - Confirmed lines 442–454 (`tick()` publish cadence/payload) untouched.
3. `test/test_unit/test_application/test_application.cpp` (lines 1254–1566): Added `ApplicationPreconditionLogDedupTest` suite using public APIs (`begin()`, `tick()`, `setMockMillis()`, `WiFi.stub_local_ip`) covering:
   - `RepeatedIdenticalCallsSuppressLogWhileEventStillPublishes`
   - `ReminderEmitsAfter60Seconds`
   - `ReminderHandlesMillisWrapAround`
   - `CauseNameAndRegressionTransitionsEmitImmediately` (cause change, blocking precondition name change, and `Configuring -> Running -> Configuring` regression within 60 s via `DampingPolicy{1000, 500, 100, 900000}`, plus `isRegression` true→false transition and repeat suppression)

### Verification Output (verbatim)
Command: `python3 scripts/check_newlib_printf.py && python3 scripts/doc_lint.py && python3 scripts/check_doc_cpp_samples.py` (exit 0)
```text
check_newlib_printf: OK (0 violations)

======================================================================
ESP32 App Foundation — Documentation C++ Sample Checker
======================================================================
Scanned files:      38
Total C++ blocks:   224
Contracts verified: 50 PASSED
Samples verified:   42 PASSED
Skipped blocks:     132 SKIPPED
Failed blocks:      0 FAILED
Elapsed time:       9.57s
======================================================================
```

Command: `pa wo verify WO-363.1` (exit 1)
```text
Error: Scope hygiene check failed for WO-363.1; modified or untracked files outside allowed_files: .agents/plugins/principal-architect-workspace/pr-362-tickable-names-and-budgets/PROJECT.md, .agents/plugins/principal-architect-workspace/pr-363-dx-and-log-noise/PROJECT.md, .agents/plugins/principal-architect-workspace/pr-363-dx-and-log-noise/wo2-read-boot-log-reset-modes/WORKORDER.md, .agents/plugins/principal-architect-workspace/programme-esp32dev-hardening/PROGRAM.md
```

### Delegated Native Test
- Per `04-mcp-tooling.md` and WO constraints, raw `pio`/`platformio`/`esptool` CLI commands were NOT invoked.
- Native unit test compilation and execution (`pio_test(environment: "native", filter: "test_unit/test_application")`) is delegated to the PA via MCP.
