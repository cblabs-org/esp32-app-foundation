---
schema_version: 1
charter:
  pr_id: PR-333
  programme_id: prog-ota-stabilisation
  slug: pr-333-ota-concurrency-events
  title: 'fix(ota,events,ble,data): EventBus ring buffers (#227), cross-task safety,
    two-step check, and deferral veto (#226)'
  branch: feat/pr-333-ota-concurrency-events
  base_branch: feat/pr-332-ota-core-safety
  depends_on:
  - PR-332
  allowed_modules:
  - include/interfaces/IOTAVerifier.hpp
  - include/types/FrameworkConfig.hpp
  - lib/ConfigManifest/
  - modules/OTAUpdateManager/
  - modules/DataManager/
  - modules/BLEManager/
  - modules/Application/Application.hpp
  - modules/Application/Application.cpp
  - test/stubs/
  - test/test_unit/test_otaUpdateManager/
  - test/test_unit/test_bleManager/
  - test/test_unit/test_dataManager/
  - test/test_unit/test_configManager/
  - test/test_unit/test_eventBus/
  - test/web/tests/ota.spec.ts
  - test/web/mocks/
  - docs/developer/event-bus.md
  - docs/developer/ota-update-system.md
  required_skills:
  - embedded-systems
  - framework-expert
  - pio-antigravity
  verification_floor:
  - python3 scripts/check_newlib_printf.py && pytest scripts/tests/ && python3 scripts/doc_lint.py
    && python3 scripts/check_doc_cpp_samples.py && python3 scripts/run_web_tests.py
  charter_locked: true
  charter_hash: 3382e3b80632e28602726154821441ffefb38ede763b137fce6204eec9734ffa
status: GRADUATED
approved_at: '2026-11-29T00:35:43.119597Z'
github_pr: null
work_orders:
- id: WO-333.1
  slug: wo1-eventbus-ring-buffers-sync
  title: EventBus ring buffers (#227), BLE fallback removal, cross-task sync, and
    ConfigManifest mutex
  complexity: architect
  status: COMPLETED
  attempts: 2
  commit_sha: 6e177b5703c6d5817af5fa891ad3223db39d59a1
- id: WO-333.2
  slug: wo2-two-step-check-and-deferral
  title: Two-step checkForUpdate(), MCP/REST/ota.js flow, and
  complexity: architect
  status: COMPLETED
  attempts: 3
  commit_sha: 5e48d535504b3d3c0df18cd20ccb02fe792fb4f6
- id: WO-333.3
  slug: wo3-tests-and-docs
  title: Comprehensive unit tests, Playwright E2E tests, and developer docs for PR-333
  complexity: standard
  status: COMPLETED
  attempts: 3
  commit_sha: 5cdff5cdbab2311cd89a5c50aa009225b08cbb87
---

# PR-333 — fix(ota,events,ble,data): EventBus ring buffers (#227), cross-task safety, two-step check, and deferral veto (#226)

## 1. PR Charter: Scope, Goals, & Non-Goals

### Scope & Goals
Resolve EventBus payload concurrency (`#227`), thread safety across tasks, two-step interactive update checks, and `#226` Part 2 consumer deferral/defaults:
1. **Resolve `#227` (EventBus Ring Buffers & Progress Throttling):**
   - In `OTAUpdateManager`: replace single `_progressEvent` struct with a fixed ring buffer (≥ 8 slots, preserving/reserving terminal `complete == true` delivery against overwrite) and throttle non-terminal `ota.progress` publishes to ≥ 2% delta OR ≥ 250 ms elapsed (always publishing initial 0%, status transitions, and terminal `complete == true` events).
   - In `DataManager`: replace single `_publishPayload` with per-source payload slots (indexed by source up to `MAX_DATA_SOURCES`) or a ring buffer so queued `data.source.health` events never tear across `EventBus` dispatch.
   - In `BLEManager`: remove `// FALLBACK(#227)` workaround (`BLEManager.cpp:749-755`) and guard `resume()` on `_otaPaused`.
   - In `docs/developer/event-bus.md`: update §2 to document the ring-buffer / per-source payload lifetime contract for async EventBus publishes.
2. **Cross-Task Synchronization:**
   - Protect shared `OTAUpdateManager` state read/written across `loopTask`, `httpd`, and `ota_worker` (`std::atomic` for `_state`, `_lastOtaError`, `_lastProgress`, `_silentCheck`, `_updatesEnabled`, `_checkNowRequested`, plus mutex protection for channel/version/error/url strings and upload buffers).
   - Protect `lib/ConfigManifest/` (`snapshotActiveToPrevious()`, `save()`, `load()`) with a mutex so concurrent `httpd` upload / `ota_worker` / main-loop calls are serialized cleanly.
3. **Two-Step Check → Confirm → Install (`modules/OTAUpdateManager/`, `ota.js`, MCP):**
   - Implement real non-flashing manifest fetch & evaluation in `checkForUpdate()` (populates available version, channel, `securityVersion`, asset `size`, `releaseNotesUrl`, and `updateAvailable` without starting flash/download).
   - Wire MCP `ota_check_now` and `POST /api/ota/check` to execute the real non-flashing check and expose available update metadata in `GET /api/ota` and `ota_get_status`.
   - Update `modules/OTAUpdateManager/web/ota.js` so users can Check Now → inspect available version/channel/security version → Confirm Install (while preserving immediate install and manual signed upload).
4. **Resolve `#226` Part 2 (Runtime Deferral Veto, Boot-Default Setters, & Scheduled Error Recovery):**
   - Add `setDeferralCheck(bool (*cb)(void* ctx), void* ctx)` (GRAVE-05 raw function pointer + `void* ctx`) consulted before automatic boot/daily update execution; when returning `true`, defer cleanly without faulting `OTAState::Error`. Manual portal/MCP/upload updates bypass the deferral check.
   - Add `setDefaultAutoCheck(bool)` and `setDefaultCheckOnBoot(bool)` honored in `applyDefaults()` and `resetConfig()` so consumers do not lose defaults on config reset.
   - Decouple `_lastError` from scheduled check gating so a failed check or download does not permanently wedge future scheduled daily checks.

### Non-Goals
- Do NOT implement `#320` PROGMEM MCP schemas, `#321` S3 PSRAM offloading, or `#230` `OTA_PREPARING` teardown (`PR-334`).
- Do NOT modify `scripts/deploy_release.py` (`PR-335`), PR `#292` exclusion-zone files, or `.agents/` dotfiles inside WOs.

## 2. Architectural Requirements, Cross-PR Interfaces, & Required Skills/Tools

- **Build & Test Tooling:** Run all native unit tests (`pio_test(environment="native", ...)`) across `test_otaUpdateManager`, `test_bleManager`, `test_dataManager`, `test_configManager`, and `test_eventBus` plus firmware compilation checks (`pio_build`) via `pio-antigravity_pio` MCP tools.
- **GRAVE-05 & Thread Safety:** `setDeferralCheck` must store `bool (*)(void*)` + `void*` (no `std::function`); `OTAUpdateManager` must never block `loopTask` in `tick()` waiting on long network mutexes (lock only for fast metadata copies).
- **Newlib-Nano:** Strictly zero `%zu`/`%llu`/`PRI*64` (`scripts/check_newlib_printf.py` must pass).

## 3. Implementation Plan & Work Order Breakdown

PR-333 is decomposed into 3 sequential, single-writer Work Orders:

1. **`WO-333.1` (`wo1-eventbus-ring-buffers-sync`, complexity: `architect`):**
   - `#227` EventBus ring buffers & throttling: `OTAUpdateManager` fixed ring buffer (8 non-terminal slots + 2 reserved terminal `complete == true` slots) with non-terminal progress throttling (`>= 2%` delta or `>= 250 ms` elapsed, always publishing initial `0%`, status transitions, and `complete == true`); `DataManager` 16-slot `_healthPayloadRing` replacing single `_publishPayload`; `BLEManager` removal of `// FALLBACK(#227)` comments and guarding `resume()` on `_otaPaused` (+ unit test); `docs/developer/event-bus.md` §2 update.
   - Cross-task synchronization: `std::atomic` scalars + `std::recursive_mutex` metadata/upload protection across `OTAUpdateManager` (`loopTask`, `httpd`, `ota_worker`) without blocking `tick()` on network/flash I/O, and `std::recursive_mutex` protection in `lib/ConfigManifest/`.
2. **`WO-333.2` (`wo2-two-step-check-and-deferral`, complexity: `architect`):**
   - Real non-flashing `checkForUpdate()` + `AvailableUpdateInfo`, `POST /api/ota/check`, `GET /api/ota` / `POST /api/ota` (`status`, `check`, `install`, preserved `checkGithub`), MCP `ota_check_now` & `ota_get_status`, and `modules/OTAUpdateManager/web/ota.js` two-step Check → Confirm → Install UI.
   - `#226` Part 2: `setDeferralCheck(bool (*cb)(void*), void* ctx)` (GRAVE-05 raw fn ptr + `ctx`) gating automatic boot/daily checks cleanly without faulting `OTAState::Error` (manual updates bypass), `setDefaultAutoCheck(bool)` / `setDefaultCheckOnBoot(bool)` honored across `applyDefaults()` / `resetConfig()` / `applyConfig()`, and scheduled check eligibility decoupled from transient `OTAState::Error` / `_lastOtaError`.
3. **`WO-333.3` (`wo3-tests-and-docs`, complexity: `standard`):**
   - Native HTTP mock hooks in `test/stubs/platform/HTTPClient.h` + `WiFiClient.h`; comprehensive GoogleTests in `test_otaUpdateManager`, `test_dataManager`, and `test_configManager`; expanded Playwright E2E tests in `test/web/tests/ota.spec.ts`; and `docs/developer/ota-update-system.md` updates.

## 4. Outcome & Session Log

<!-- pa:graduation-summary start -->
### Graduation Summary (`PR-333` / `pr-333-ota-concurrency-events` — `GRADUATED`)

- **Completed Date:** 2026-11-29
- **Graduation Mode:** `builtin`
- **Latest Audit:** Round 1 — `APPROVED` (`3d7709c8ee13`)

| WO-ID | Status | Attempts | Commit SHA |
|---|---|---|---|
| WO-333.1 | COMPLETED | 2 | `6e177b5703c6` |
| WO-333.2 | COMPLETED | 3 | `5e48d535504b` |
| WO-333.3 | COMPLETED | 3 | `5cdff5cdbab2` |
<!-- pa:graduation-summary end -->
