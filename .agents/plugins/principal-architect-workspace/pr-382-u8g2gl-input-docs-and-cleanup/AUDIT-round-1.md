---
schema_version: 1
pr_id: PR-382
github_pr: null
audit_round: 1
head_sha: e9d66fc84aac1d0e1e51ca7d7f0051f108826e1b
auditor_harness: antigravity
verdict: APPROVED
findings:
- id: NON-BLOCKING-1
  axis: test_quality
  file_path: test/test_unit/test_u8g2glDisplay/test_u8g2gl_input.cpp
  line_range: L10-L13
  summary: 'The file header comment states that the suite covers fault discard, and
    U8G2GLDisplayModule::_drainPendingInput() explicitly discards queued input when
    _faultMode is true (modules/U8G2GLDisplay/U8G2GLDisplay.cpp:1570), but none of
    the 5 tests under #ifdef WITH_U8G2GL_INPUT construct a mismatched panel (g_native_u8g2_use_256x64
    = 0) to verify queued events are drained and discarded without calling resetActivity()
    or u8g2gl_dispatch().'
  remediation: 'Optional follow-up: add a FaultModeDiscardsQueuedInputWithoutDispatch
    test under #ifdef WITH_U8G2GL_INPUT (or trim fault discard from the file header).'
- id: NON-BLOCKING-2
  axis: invariants
  file_path: .agents/skills/framework-expert/systems/display/screensaver.md
  line_range: L30-L31
  summary: L30 states U8G2GLDisplayEvents::DISPLAY_SLEEP (display.sleep) is emitted
    when entering sleep/screensaver. In modules/U8G2GLDisplay/U8G2GLDisplay.cpp:491-497,
    DISPLAY_SLEEP and DISPLAY_WAKE are published strictly on wasBlanked != isBlanked
    (_screensaver.isBlanked()), not when entering Dimmed mode where the bouncing clock
    screensaver first appears.
  remediation: Clarify that DISPLAY_SLEEP / DISPLAY_WAKE fire on the Blanked transition
    (not Dimmed).
- id: NON-BLOCKING-3
  axis: invariants
  file_path: .agents/skills/framework-expert/systems/display/custom-boards.md
  line_range: L36-L36
  summary: L36 states WeatherScreenController buffers char[] values so tick() updates
    subjects with zero heap allocation (echoing sample-app/src/WeatherScreenController.hpp:13).
    As recorded in PR-381 Audit R1 NON-BLOCKING-3, sample-app/src/WeatherScreenController.cpp:71,81
    calls _dataProvider->getUnits() and _dataProvider->getCondition() returning std::string
    by value (sample-app/src/WeatherModule.hpp:246-270), which allocates on the heap
    when condition strings exceed libstdc++ SSO (~15 B).
  remediation: Soften L36 to note without heap allocation in the controller itself
    (or add buffer-filling const getter overloads to IWeatherDataProvider in a follow-up).
- id: NON-BLOCKING-4
  axis: scope_hygiene
  file_path: .agents/skills/framework-expert/systems/display/u8g2gl-display.md
  line_range: L112-L115
  summary: Minor cross-doc table inconsistency vs modules/U8G2GLDisplay/README.md:47,51
    and docs/developer/adr/adr-u8g2gl-display-integration.md:104,108 — L112 describes
    root esp32s3nano as 8 MB+ flash (instead of 16 MB flash) and L115 puts an em-dash
    in the delta column for sample-app esp32dev_all_on (instead of -3,008 B).
  remediation: Optional polish to match README.md and the ADR verbatim.
---

<!-- pa:audit pr_id=PR-382 round=1 head_sha=e9d66fc84aac1d0e1e51ca7d7f0051f108826e1b verdict=APPROVED blocking=0 major=0 minor=4 -->

**Audit Verdict:** APPROVED (0 blocking, 4 non-blocking)

# Cold-Firewall Audit — PR-382 (Round 1)

- **Branch:** `feat/pr-382-u8g2gl-input-docs-and-cleanup`
- **Base Branch:** `feat/pr-381-u8g2gl-cutover-and-retire-legacy` (`bbf0807621b0158d38633e0bbe85ea0f6ff50778`)
- **Audited HEAD:** `e9d66fc84aac1d0e1e51ca7d7f0051f108826e1b`
- **Verdict:** **APPROVED** (0 blocking, 4 non-blocking)


## 1. Five-Axis Audit Summary

1. **Charter Scope & Hygiene (`scope_hygiene`) — PASS (1 minor note)**
   - Verified all 54 changed files in `git diff --name-status bbf08076..e9d66fc8`: 49 lie strictly inside `charter.allowed_modules` and 5 lie inside `.agents/plugins/principal-architect-workspace/pr-382-u8g2gl-input-docs-and-cleanup/`.
   - Zero diff entries in `platformio.ini`, `hardware/`, `sample-app/`, `template-app/`, `uidesign/`, `scripts/`, `.github/`, or `lib/`. Historical `[1.0.0-beta.1]` entries in `CHANGELOG.md` are untouched.
   - `git diff --check bbf08076..e9d66fc8` exits `0`. Minor cross-doc table polish noted in `NON-BLOCKING-4`.

2. **Spec Alignment & Metric Accuracy (`spec_alignment`) — PASS**
   - Full 40-char pin `f1882b87f2130c83ea78afe9b7428ec49813d73a` matches `modules/U8G2GLDisplay/library.json` and `uidesign/ssd1322-256x64/u8g2gl/library.json`.
   - Exact arithmetic verified: delta range `+20,340 B` to `+22,280 B` = `+19.9–21.8 KiB` (`+20.3–22.3 KB` decimal); `root esp32dev_ota` `86,885 B` = `84.8 KiB` free; `sample-app esp32dev_all_on` `-3,008 B` (`98.6%` via `WARN` ceiling; `INFO` overflowed at `100.8%`).
   - `PR-382` vs `PR-381` `esp32dev` ELF parity verified directly: `Flash: 1,390,355 B` (`+0 B`), `Flash Code: 1,003,876 B` (`+0 B`), `IRAM: 91,979 B` (`+0 B`), `.bss: 41,768 B` (`+0 B`), `Total image: 1,390,612 B` (`+0 B`); `Flash Data` / `.rodata` shifted `-16 B` and `.data` / `RAM` shifted `+16 B` (`59,576 -> 59,592`), summing identically (`294,757 B`).
   - Verified 6 interfaces, 8 XML screens, 31/31 subjects, schema v3 + `sleepTimeout` migration, `U8G2GLFaultScreen`, `localtime_r()`, 2 KB tear-free snapshot + `captureStoredPNG()` rationale, `portalBuilder.py`, `scripts/u8g2gl_generate.py`, breaking SemVer impact, bench gate, manual draft PR `#292` closure reminder, and all 4 follow-ups.
   - Verified `u8g2gl_dispatch()` vs generated `ui_dispatch()` directly in `.pio/libdeps/esp32dev/u8g2gl/`.
   - Retired-symbol cleanup verified: only historical, retired, `#error` contract, migration, and `[1.0.0-beta.1]` references remain.
   - Relative markdown link integrity: **364 checked across 45 modified/added markdown files, `0` broken**.

3. **Invariants & Edge Cases (`invariants`, `edge_cases`) — PASS (2 minor notes)**
   - Strict `#ifdef WITH_U8G2GL_INPUT` isolation; zero-heap `std::array<u8g2gl_event_t, 16>` queue under existing `_pendingEventMutex`; no nested mutex locks; release/acq_rel atomic handoff; `int64_t` overflow safety on `INT32_MIN`; active-state `resetActivity()` + wake-and-swallow; `_faultMode` drain discard.
   - Minor doc notes: `NON-BLOCKING-2` (`DISPLAY_SLEEP` fires on Blanked transition, not Dimmed) and `NON-BLOCKING-3` (`WeatherScreenController` `std::string` SSO caveat).

4. **Test Quality & Anti-Reward-Hacking (`test_quality`) — PASS (1 minor note)**
   - `#ifndef WITH_U8G2GL_INPUT`: `DisabledInputIsStrictNoOp` asserts `0` subscribers across all 3 topics and unchanged screensaver state.
   - `#ifdef WITH_U8G2GL_INPUT`: 5 real tests against real `u8g2gl_obj` / `u8g2gl_focus_stop` / `u8g2gl_obj_event` / `u8g2gl_dispatch()` (no mocks). `NON-BLOCKING-1` notes `_faultMode` discard is untested despite header comment.

5. **Security & Safety — PASS**
   - Zero leaked secrets/paths across all 1,673 non-PA added lines, zero unsafe C string functions, zero Newlib-nano printf violations, zero prohibited operations.


## 2. Independent Verification & Recorded Build/Test Evidence

- `python3 scripts/doc_lint.py`: exit `0`
- `python3 scripts/check_doc_cpp_samples.py`: `39 files, 220 blocks, 47 contracts PASSED, 40 samples PASSED, 133 SKIPPED, 0 FAILED`
- `python3 scripts/check_newlib_printf.py`: `OK (0 violations)`
- `/usr/local/bin/python3 -m pytest scripts/tests/ -q`: `377 passed in 1.89s`
- `python3 -m json.tool .agents/skills/framework-expert/skill_manifest.json > /dev/null`: `JSON OK`
- `git diff --check bbf08076..e9d66fc8`: exit `0`
- Relative markdown links: `364 checked, 0 broken`
- `esp32dev` (`build-2026-12-25T17-18-08-930Z-b5fe9237.log`): `SUCCESS`, `Flash: 1,390,355 B (88.4%)`, `RAM: 59,592 B (18.2%)`, `Total image: 1,390,612 B`, `[web-tests] 111 passed`
- `native` (`test-2026-12-25T17-25-23-130Z-4e96c44a.log`): `992/992 succeeded`
- `native test_unit/test_u8g2glDisplay` (`test-2026-12-25T17-18-05-436Z-f0ac9151.log`): `33/33 succeeded`
- Host `g++ -DWITH_U8G2GL_INPUT` GTest binary (run by `WO-382.1` worker; not re-executed by read-only auditor): `5/5 passed (2 ms)`


## 3. Pre-Merge Human Gates & Reminders

- **Hardware bench verification gate:** Physical validation on `esp32s3nano` + `esp32dev` SSD1322 (Tag → Build → Flash per `.agents/rules/03-versioning.md`) remains mandatory before final human merge.
- **Manual GitHub cleanup:** Close superseded draft PR `#292` manually (`local_git` mode).
- **Tracked follow-ups:** Remove obsolete exemptions in `scripts/check_doc_cpp_samples.py:42-44`, refresh `.github/workflows/ci.yml:200-201`, update `include/interfaces/IBootReporter.hpp:17`, and queue `DisplayServiceHelper::registerBrightnessRoute()` thread-safely.
