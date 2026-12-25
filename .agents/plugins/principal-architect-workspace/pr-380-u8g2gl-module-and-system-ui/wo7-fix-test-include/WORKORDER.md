---
schema_version: 1
wo_id: WO-380.7
pr_id: PR-380
title: Use bare library header includes in test_u8g2glDisplay so PIO LDF resolves
  and links all deps
complexity: mechanical
depends_on:
- WO-380.6
status: COMPLETED
allowed_files:
- test/test_unit/test_u8g2glDisplay/test_carousel_and_events.cpp
- test/test_unit/test_u8g2glDisplay/test_config.cpp
- test/test_unit/test_u8g2glDisplay/test_lifecycle.cpp
- test/test_unit/test_u8g2glDisplay/test_render_gating.cpp
- test/test_unit/test_u8g2glDisplay/test_snapshot.cpp
forbidden_files:
- modules/
- hardware/
- src/
- platformio.ini
required_skills:
- framework-expert
verification_command: python3 -c "import pathlib; d = pathlib.Path('test/test_unit/test_u8g2glDisplay');
  bad = ['U8G2GLDisplay/U8G2GLDisplay.hpp', 'Application/Application.hpp', 'EventBus/EventBus.hpp',
  'MCPServer/MCPToolRegistry.hpp']; files = ['test_carousel_and_events.cpp','test_config.cpp','test_lifecycle.cpp','test_render_gating.cpp','test_snapshot.cpp'];
  txt = '\n'.join((d/f).read_text() for f in files); assert not any(b in txt for b
  in bad), [b for b in bad if b in txt]; print('INCLUDES OK')"
max_attempts: 5
max_structural_failures: 2
spec_hash: e02ed40c1a3cb0ceb0932b21b8064179f4e11b7f6fe209c20582842ab91164ab
completion:
  status: COMPLETED
  attempt_num: 1
  receipt_id: null
  commit_sha: null
  files_modified:
  - test/test_unit/test_u8g2glDisplay/test_carousel_and_events.cpp
  - test/test_unit/test_u8g2glDisplay/test_config.cpp
  - test/test_unit/test_u8g2glDisplay/test_lifecycle.cpp
  - test/test_unit/test_u8g2glDisplay/test_render_gating.cpp
  - test/test_unit/test_u8g2glDisplay/test_snapshot.cpp
  verification_summary: 'verification_command exit 0 (INCLUDES OK: replaced all 4
    module-prefix includes with bare headers in 5 test files).'
  out_of_scope_findings: []
  escalation_request: null
  decisions_made: []
  dead_ends: []
---

# WO-380.7 — Use bare library header includes in `test_u8g2glDisplay`

## 1. Role & Objective

When `pio_test` compiled `test_unit/test_u8g2glDisplay` against real `u8g2gl@0.29.8+sha.f1882b8`, `test_carousel_and_events.cpp:22` failed with `OtaBootState.hpp: No such file` because module-prefixed includes (`"Application/Application.hpp"`, `"U8G2GLDisplay/U8G2GLDisplay.hpp"`, etc.) resolve via `-I modules` and bypass PlatformIO LDF library/dependency discovery (unlike `test_lvglDisplay/` which uses bare `"LVGLDisplay.hpp"`, `"Application.hpp"`, etc.).

## 2. Strict Boundary Box & Constraints

- Allowed files: the 5 test files listed above ONLY.

## 3. Line-Item Instructions

Replace:
- `#include "U8G2GLDisplay/U8G2GLDisplay.hpp"` -> `#include "U8G2GLDisplay.hpp"` (all 5 files)
- `#include "EventBus/EventBus.hpp"` -> `#include "EventBus.hpp"` (`test_carousel_and_events.cpp`)
- `#include "Application/Application.hpp"` -> `#include "Application.hpp"` (`test_carousel_and_events.cpp`)
- `#include "MCPServer/MCPToolRegistry.hpp"` -> `#include "MCPToolRegistry.hpp"` (`test_lifecycle.cpp`)

## 4. Verification

- Run `verification_command` directly, update Part II (`status: COMPLETED`, `verification_summary` <= 200 chars), and reply via `send_message`.

## Completion Report
<!-- Written by the Tier 3 Worker at task completion -->

- **Status:** COMPLETED (verification command exited `0`; ready for Tier 2 PA `pio_test` execution).
- **Files Modified (strictly within `allowed_files`):**
  - `test/test_unit/test_u8g2glDisplay/test_carousel_and_events.cpp` (lines 20-22: `U8G2GLDisplay/U8G2GLDisplay.hpp`, `EventBus/EventBus.hpp`, `Application/Application.hpp` -> bare headers)
  - `test/test_unit/test_u8g2glDisplay/test_config.cpp` (line 17: `U8G2GLDisplay/U8G2GLDisplay.hpp` -> `U8G2GLDisplay.hpp`)
  - `test/test_unit/test_u8g2glDisplay/test_lifecycle.cpp` (lines 21-22: `U8G2GLDisplay/U8G2GLDisplay.hpp`, `MCPServer/MCPToolRegistry.hpp` -> bare headers)
  - `test/test_unit/test_u8g2glDisplay/test_render_gating.cpp` (line 16: `U8G2GLDisplay/U8G2GLDisplay.hpp` -> `U8G2GLDisplay.hpp`)
  - `test/test_unit/test_u8g2glDisplay/test_snapshot.cpp` (line 21: `U8G2GLDisplay/U8G2GLDisplay.hpp` -> `U8G2GLDisplay.hpp`)
- **Verification Summary:** Exact `verification_command` exited `0` (`INCLUDES OK`).
- **Notes:** No raw `pio` CLI executed; pre-existing dirty PA workspace files untouched. `receipt_id` and `commit_sha` left `null` (not committed; `pa-daemon_pa` MCP server unavailable in this session).
