---
schema_version: 1
wo_id: WO-380.5
pr_id: PR-380
title: Wire pinned u8g2gl into [env:native] lib_deps/include paths and use relative
  ../IU8G2GLScreen.hpp
complexity: mechanical
depends_on:
- WO-380.4
status: COMPLETED
allowed_files:
- platformio.ini
- modules/U8G2GLDisplay/screens/DiagnosticsScreen.hpp
- modules/U8G2GLDisplay/screens/SystemScreens.hpp
forbidden_files:
- modules/U8G2Display/
- hardware/
- src/
- sample-app/
- template-app/
- uidesign/
required_skills:
- framework-expert
verification_command: python3 -c "import configparser, pathlib; p = configparser.ConfigParser();
  p.read('platformio.ini'); assert 'WITH_DISPLAY_U8G2' in p['env:native']['build_flags'];
  assert 'WITH_DISPLAY_U8G2GL' not in p['env:native']['build_flags']; assert 'u8g2gl'
  in p['env:native']['lib_deps']; assert not any('u8g2gl' in s for s in p.sections()
  if s.startswith('env:')); assert '#include \"../IU8G2GLScreen.hpp\"' in pathlib.Path('modules/U8G2GLDisplay/screens/DiagnosticsScreen.hpp').read_text();
  assert '#include \"../IU8G2GLScreen.hpp\"' in pathlib.Path('modules/U8G2GLDisplay/screens/SystemScreens.hpp').read_text()"
  && python3 scripts/check_newlib_printf.py
max_attempts: 5
max_structural_failures: 2
spec_hash: 88191e5c4a9a89aa04c0c6a6de911cdcdd04e6a8570a8e051b8b3b7da0bf345c
completion:
  status: COMPLETED
  attempt_num: 1
  receipt_id: null
  commit_sha: null
  files_modified:
  - platformio.ini
  - modules/U8G2GLDisplay/screens/DiagnosticsScreen.hpp
  - modules/U8G2GLDisplay/screens/SystemScreens.hpp
  verification_summary: 'Exact verification_command exited 0 (check_newlib_printf OK, 0 violations); [env:native] wired with -I .pio/libdeps/native/u8g2gl/src, -I uidesign/ssd1322-256x64/u8g2gl/generated, and ${u8g2gl.lib_deps} while keeping -DWITH_DISPLAY_U8G2 intact; DiagnosticsScreen.hpp and SystemScreens.hpp updated to ../IU8G2GLScreen.hpp.'
  out_of_scope_findings: []
  escalation_request: null
  decisions_made: []
  dead_ends: []
---

# WO-380.5 — Wire pinned u8g2gl into [env:native] lib_deps/include paths and use relative ../IU8G2GLScreen.hpp

## 1. Role & Objective

You are a Tier 3 Execution Worker (`pa-engineer`) executing `WO-380.5` for `PR-380` (`prog-u8g2gl-display`).
When Tier 2 PA ran `pio_test(environment: "native", filter: "test_unit/test_u8g2glDisplay")`, PlatformIO failed to discover/install `u8g2gl#f1882b87` from `modules/U8G2GLDisplay/library.json` alone and could not locate `core/u8g2gl_version.h`, `ui.hpp`, or `IU8G2GLScreen.hpp` from test translation units. Make the minimal surgical fix so `pio_test(environment: "native", filter: "test_unit/test_u8g2glDisplay")` compiles, links, and executes cleanly against the real pinned `cblabs-org/u8g2gl#f1882b87` without switching any target off `WITH_DISPLAY_U8G2`.

## 2. Strict Boundary Box & Constraints

- **Allowed files (strict):** `platformio.ini`, `modules/U8G2GLDisplay/screens/DiagnosticsScreen.hpp`, `modules/U8G2GLDisplay/screens/SystemScreens.hpp`.
- **Forbidden:** Do NOT remove or rename `WITH_DISPLAY_U8G2`, do NOT add `WITH_DISPLAY_U8G2GL`, do NOT add any new `[env:*]` section, and do NOT modify any hardware environment (`[env:base_esp32]`, `[env:esp32dev*]`, `[env:esp32s3nano*]`, `[env:crowpanel-128-rotary]`).
- **NO raw `pio`/`platformio` CLI.**

## 3. Line-Item Instructions

1. **`platformio.ini` (`[env:native]` ONLY):**
   - Add `-I .pio/libdeps/native/u8g2gl/src` right after `-I .pio/libdeps/native/U8g2/src/clib`.
   - Add `-I uidesign/ssd1322-256x64/u8g2gl/generated` right after `-I .pio/libdeps/native/u8g2gl/src`.
   - Add `${u8g2gl.lib_deps}` to `[env:native]`'s `lib_deps` (keeping `ArduinoJson` and `U8g2` unchanged).
   - Confirm with `git diff platformio.ini` that NO other section or flag changed (`-DWITH_DISPLAY_U8G2` remains untouched!).
2. **`modules/U8G2GLDisplay/screens/DiagnosticsScreen.hpp`:**
   - Change `#include "IU8G2GLScreen.hpp"` -> `#include "../IU8G2GLScreen.hpp"`.
3. **`modules/U8G2GLDisplay/screens/SystemScreens.hpp`:**
   - Change `#include "IU8G2GLScreen.hpp"` -> `#include "../IU8G2GLScreen.hpp"`.

## 4. Verification, Cryptographic Receipt & Issue Surfacing

- Run the exact `verification_command` directly and verify exit `0`.
- Leave all modified files cleanly in place (do NOT touch pre-existing dirty PA workspace files) and report back via `send_message`.

## Completion Report
<!-- Written by the Tier 3 Worker at task completion -->

- **Status:** COMPLETED (verification command exited `0`; ready for Tier 2 PA `pio_test` execution).
- **Files Modified (strictly within `allowed_files`):**
  - `platformio.ini` (`[env:native]` only: added `-I .pio/libdeps/native/u8g2gl/src` and `-I uidesign/ssd1322-256x64/u8g2gl/generated` immediately after `-I .pio/libdeps/native/U8g2/src/clib`, and added `${u8g2gl.lib_deps}` to `lib_deps`; `-DWITH_DISPLAY_U8G2` and all other sections unchanged)
  - `modules/U8G2GLDisplay/screens/DiagnosticsScreen.hpp` (line 19: `#include "IU8G2GLScreen.hpp"` -> `#include "../IU8G2GLScreen.hpp"`)
  - `modules/U8G2GLDisplay/screens/SystemScreens.hpp` (line 18: `#include "IU8G2GLScreen.hpp"` -> `#include "../IU8G2GLScreen.hpp"`)
- **Verification Summary:**
  - Exact `verification_command`: **PASSED** (exit `0`; `check_newlib_printf: OK (0 violations)`).
  - `git diff -- platformio.ini modules/U8G2GLDisplay/screens/DiagnosticsScreen.hpp modules/U8G2GLDisplay/screens/SystemScreens.hpp`: confirmed minimal +3/-0 lines in `platformio.ini` (`[env:native]` only) and 1-line include updates in each header.
- **Notes:** No raw `pio` CLI executed; pre-existing dirty PA workspace files untouched.
