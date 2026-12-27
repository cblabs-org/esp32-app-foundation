---
schema_version: 1
pr_id: PR-385
github_pr: null
audit_round: 1
head_sha: 66b18b63a0d70d114a4c565153bed9b15a2b594d
auditor_harness: antigravity
verdict: APPROVED
findings:
- id: NON-BLOCKING-1
  axis: invariants
  file_path: modules/DataManager/DataManager.cpp
  line_range: L210-L220
  summary: DataManager::_workerTask is a plain TaskHandle_t rather than std::atomic<TaskHandle_t>.
    setNetworkReady(true) reads _workerTask (line 214) and calls xTaskNotifyGive(_workerTask)
    (line 215) on the ESP-IDF default event loop task (sys_evt), while begin() writes
    _workerTask and ~DataManager() reads/clears it (lines 153-156). Under normal boot
    sequencing (setNetworkReady(false) before begin(), non-blocking WifiManager::begin()
    with 2s debounce, and Application staying alive on target) these accesses do not
    overlap, and the pattern matches existing queueDataJob()/requestPriorityFetch()
    usage. Note also that ESP-IDF esp_event_handler_instance_unregister() in ~DataManager()
    prevents future dispatch but does not synchronize an already-in-flight callback
    on sys_evt.
  remediation: No change required for PR-385. Optionally, in a future DataManager
    concurrency hardening pass, store _workerTask as std::atomic<TaskHandle_t> or
    guard notification with a dedicated lifecycle mutex if DataManager destruction
    on target ever becomes dynamic.
- id: NON-BLOCKING-2
  axis: edge_cases
  file_path: modules/DataManager/DataManager.cpp
  line_range: L189-L197
  summary: setEventBus() tracks a single combined flag (_wifiSubscribed = okConn ||
    okDisc) rather than separate per-topic subscription flags. On partial subscription
    failure, unsubscribe() is called for both topics (safe because EventBus::unsubscribe()
    returns false with ESP_LOGD when absent), and there is no automatic retry for
    the failed topic unless setEventBus() is called again.
  remediation: No change required for PR-385. Partial subscribe failure is already
    logged via ESP_LOGW and handled safely on unsubscribe; separate per-topic booleans
    can be considered if EventBus subscribe failures are ever made retriable.
- id: NON-BLOCKING-3
  axis: test_quality
  file_path: test/test_unit/test_application/test_application.cpp
  line_range: L2010-L2012
  summary: WifiEnabled_StartsDataManagerGatedAndTracksWifiEvents asserts EXPECT_FALSE(app.getDataManager().isNetworkReady())
    after publishing WifiEvents::WIFI_DISCONNECTED, but does not call app.tick() again
    to assert src.fetchCount remains 1 at the Application layer (though DataManagerTest::NetworkGate_PausesOnWifiDisconnectedWithoutPoisoningHealthAndResumesOnReconnect
    thoroughly covers post-disconnect pause and health preservation).
  remediation: 'Optional future test polish: advance simulated time / interval or
    add a priority fetch + app.tick() check after WIFI_DISCONNECTED to confirm end-to-end
    gating across disconnect at the Application layer.'
---

<!-- pa:audit pr_id=PR-385 round=1 head_sha=66b18b63a0d70d114a4c565153bed9b15a2b594d verdict=APPROVED blocking=0 major=0 minor=3 -->

**Audit Verdict:** APPROVED (0 blocking, 3 non-blocking)

# Cold-Firewall Audit — PR-385 (Round 1)

- **PR:** `PR-385` (`fix(DataManager): gate background fetches on WiFi readiness (Resolves #380)`)
- **Programme:** `prog-datamanager-wifi-readiness`
- **Branch:** `fix/pr-385-datamanager-wifi-readiness`
- **Base Commit (`main`):** `4513fcc640f0007a7a6c27b2b50b678cf4d82af0`
- **Audited HEAD:** `66b18b63a0d70d114a4c565153bed9b15a2b594d`
- **Work Order:** `WO-385.1` (`wo1-wifi-readiness-gate`)
- **Verdict:** **APPROVED** (0 blocking, 3 non-blocking)


## 5-Axis Evaluation

| Axis | Score | Notes |
| --- | --- | --- |
| `spec_alignment` | 5/5 | Every locked requirement in `PROJECT.md` Part I and `WO-385.1` is met: `setNetworkReady(bool)` / `isNetworkReady()` public API, `std::atomic<bool> _networkReady{true}`, `_wifiSubscribed`, static `_onWifiConnected` / `_onWifiDisconnected`, clean subscribe/unsubscribe in `setEventBus(EventBus*)`, unsubscribe before `vTaskDelete(_workerTask)` in `~DataManager()`, `xTaskNotifyGive(_workerTask)` on `false -> true`, early return in both `drainJobs()` and `executeLoop()` before `_registryMutex` and before clearing `priorityRequested`, CG-17 (`#146`) orthogonality preserved (`appRunning = true` and `fetchesWhileConfiguring()` / `priorityRequested` untouched once connected), `Application::begin()` Step 12 gates when `wifiEnabled == true` before `_dataManager.begin()`, and all 7 requested unit tests added. |
| `invariants` | 5/5 | Atomic memory ordering is properly paired (`exchange(ready, std::memory_order_acq_rel)` / `load(std::memory_order_acquire)`). `setNetworkReady()` acquires no mutex, eliminating deadlock/lock-ordering risk. Early return in `executeLoop()` precedes `MutexLock lock(_registryMutex)` and `r.priorityRequested = false`. No missed wakeup against `ulTaskNotifyTake(pdTRUE, pdMS_TO_TICKS(100))`. `DataManager.hpp` already includes `<atomic>` (line 26) and adds no circular `Application.hpp` / `WifiManager.hpp` includes. Destruction order in `Application.hpp` declares `_eventBus` (line 606) before `_dataManager` (line 630), so `_dataManager` unsubscribes before `_eventBus` is destroyed. `WifiManager::begin()` (lines 330-351) is non-blocking (`WIFI_OFF`, 2s timer), so `WIFI_CONNECTED` cannot fire before Step 12; `WIFI_CONNECTED` is only published in `onStaConnected()` (line 456) after STA association and `WiFi.localIP()` (lwIP initialized). See `NON-BLOCKING-1`. |
| `edge_cases` | 5/5 | Null `ctx` checked in both callbacks; `setEventBus(nullptr)` and `bus1 -> bus2` re-binds cleanly detach prior bus; `_workerTask != nullptr` checked before `xTaskNotifyGive()`; partial subscription failures log `ESP_LOGW` and unsubscribe safely; standalone usage and `wifiEnabled == false` apps default to ready (`true`). Queued jobs during disconnect remain buffered in `_jobQueue` (bounded depth 8) until reconnect, matching charter intent. See `NON-BLOCKING-2`. |
| `test_quality` | 5/5 | All 5 `DataManagerTest` tests and 2 `ApplicationNetworkGateTest` tests exercise real behavior (verified `Application::tick()` drives `_dataManager.processNext()` at `Application.cpp:482` under `#ifndef ESP_PLATFORM`). Priority-latch test properly fetches once first so the interval has not elapsed before gating and asserting immediate execution on reconnect without advancing time. Health preservation (`Unknown` / `Healthy`, `consecutiveFailures == 0`) and urgent-before-normal drain order are asserted. Stack-local `EventBus` instances are cleanly detached before scope exit to avoid dangling pointers in `DataManagerTest::TearDown()`. See `NON-BLOCKING-3`. |
| `scope_hygiene` | 5/5 | `git diff --name-only 4513fcc640f0007a7a6c27b2b50b678cf4d82af0..66b18b63a0d70d114a4c565153bed9b15a2b594d` contains only the 5 allowed source/test files (`modules/Application/Application.cpp`, `modules/DataManager/DataManager.cpp`, `modules/DataManager/DataManager.hpp`, `test/test_unit/test_application/test_application.cpp`, `test/test_unit/test_dataManager/test_main.cpp`) plus the 2 PR-385 workspace files (`PROJECT.md`, `WORKORDER.md`). `git status --porcelain -- modules/ test/ .agents/plugins/principal-architect-workspace/pr-385-datamanager-wifi-readiness/` is clean. Zero touches to `prog-u8g2gl-display`, `sample-app/`, or `modules/U8G2GLDisplay/`, zero stray artifacts, zero personal/internal identifiers. |


## Verification Evidence

- **Re-run independently during audit (read-only):**
  - `python3 scripts/check_newlib_printf.py`: exit `0` (`check_newlib_printf: OK (0 violations)`)
  - `git diff --name-only 4513fcc640f0007a7a6c27b2b50b678cf4d82af0..66b18b63a0d70d114a4c565153bed9b15a2b594d`: strictly scoped (7 files)
  - `git status --porcelain -- modules/ test/ .agents/plugins/principal-architect-workspace/pr-385-datamanager-wifi-readiness/`: clean
- **Reported against `66b18b63a0d70d114a4c565153bed9b15a2b594d` (accepted; known `pa_wo_verify` bug `#30` noted on pre-existing dirty legacy PA/memory files):**
  - `pio_test` (`native`): PASSED (`1187/1187`, incl. `test_dataManager` and `test_application`)
  - `pio_test` (`native_ha`): PASSED (`1211/1211`)
  - `pio_build` (`esp32dev`): PASSED (RAM `59,424 B`; Flash bin `1,370,544 / 1,572,864 B` = `87.1%`, `197.6 KB` free — pre-existing `[WARNING > 85.0%]` headroom note, not caused by PR-385)
  - `pio_build` (`esp32s3nano`): PASSED (RAM `61,676 B`; Flash bin `1,401,104 / 4,194,304 B` = `33.4%`, `2,727.7 KB` free `[OK]`)
  - `pio_build` (`sample-app esp32s3nano`): PASSED (RAM `62,060 B`; Flash bin `1,480,176 / 4,194,304 B` = `35.3%`, `2,650.5 KB` free `[OK]`)


## Notes

- No blocking issues found. Ready to proceed to PR finalization per the programme workflow.
