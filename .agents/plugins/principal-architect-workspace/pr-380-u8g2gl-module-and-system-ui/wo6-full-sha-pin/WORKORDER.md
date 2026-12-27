---
schema_version: 1
wo_id: WO-380.6
pr_id: PR-380
title: Use full 40-char commit SHA f1882b87f2130c83ea78afe9b7428ec49813d73a for git+https
  u8g2gl pin
complexity: mechanical
depends_on:
- WO-380.5
status: COMPLETED
allowed_files:
- platformio.ini
- modules/U8G2GLDisplay/library.json
- uidesign/ssd1322-256x64/u8g2gl/library.json
forbidden_files:
- modules/U8G2Display/
- hardware/
- src/
- sample-app/
- template-app/
required_skills:
- framework-expert
verification_command: python3 -c "import pathlib; sha = 'f1882b87f2130c83ea78afe9b7428ec49813d73a';
  [None for f in ('platformio.ini','modules/U8G2GLDisplay/library.json','uidesign/ssd1322-256x64/u8g2gl/library.json')
  if (f'u8g2gl.git#{sha}' in pathlib.Path(f).read_text()) or (_ for _ in ()).throw(AssertionError(f'missing
  full SHA in {f}'))]; print('FULL SHA OK')"
max_attempts: 5
max_structural_failures: 2
spec_hash: a70f456cfd645353c9e967fe99530d8e3053922668db4bcb933caabaeba419ae
completion:
  status: COMPLETED
  attempt_num: 1
  receipt_id: null
  commit_sha: null
  files_modified:
  - platformio.ini
  - modules/U8G2GLDisplay/library.json
  - uidesign/ssd1322-256x64/u8g2gl/library.json
  verification_summary: 'verification_command exit 0 (FULL SHA OK: u8g2gl.git#f1882b87f2130c83ea78afe9b7428ec49813d73a
    present in all 3 files).'
  out_of_scope_findings: []
  escalation_request: null
  decisions_made: []
  dead_ends: []
---

# WO-380.6 — Use full 40-char commit SHA f1882b87f2130c83ea78afe9b7428ec49813d73a for git+https u8g2gl pin

## 1. Role & Objective

You are a Tier 3 Execution Worker (`pa-engineer`) executing `WO-380.6` for `PR-380` (`prog-u8g2gl-display`).
When `pio_test` attempted `git fetch --depth=1 origin f1882b87`, GitHub returned `fatal: couldn't find remote ref f1882b87` because shallow fetch requires the full 40-character SHA. Replace `#f1882b87` with `#f1882b87f2130c83ea78afe9b7428ec49813d73a` in all three manifest/config files.

## 2. Strict Boundary Box & Constraints

- **Allowed files (strict):** `platformio.ini`, `modules/U8G2GLDisplay/library.json`, `uidesign/ssd1322-256x64/u8g2gl/library.json`.
- Replace ONLY the URL fragment `u8g2gl.git#f1882b87` -> `u8g2gl.git#f1882b87f2130c83ea78afe9b7428ec49813d73a`.
- **NO raw `pio`/`platformio` CLI.**

## 3. Line-Item Instructions

1. `platformio.ini`: `https://github.com/cblabs-org/u8g2gl.git#f1882b87` -> `https://github.com/cblabs-org/u8g2gl.git#f1882b87f2130c83ea78afe9b7428ec49813d73a`.
2. `modules/U8G2GLDisplay/library.json`: same replacement.
3. `uidesign/ssd1322-256x64/u8g2gl/library.json`: same replacement.

## 4. Verification, Cryptographic Receipt & Issue Surfacing

- Run the exact `verification_command` directly and verify exit `0`.
- Update Part II of `wo6-full-sha-pin/WORKORDER.md` (`status: COMPLETED`) and send summary via `send_message`.

## Completion Report
<!-- Written by the Tier 3 Worker at task completion -->

- **Status:** COMPLETED (verification command exited `0`; ready for Tier 2 PA `pio_test` execution).
- **Files Modified (strictly within `allowed_files`):**
  - `platformio.ini` (line 157: `u8g2gl.git#f1882b87` -> `u8g2gl.git#f1882b87f2130c83ea78afe9b7428ec49813d73a`)
  - `modules/U8G2GLDisplay/library.json` (line 21: `u8g2gl.git#f1882b87` -> `u8g2gl.git#f1882b87f2130c83ea78afe9b7428ec49813d73a`)
  - `uidesign/ssd1322-256x64/u8g2gl/library.json` (line 16: `u8g2gl.git#f1882b87` -> `u8g2gl.git#f1882b87f2130c83ea78afe9b7428ec49813d73a`)
- **Verification Summary:** Exact `verification_command` exited `0` (`FULL SHA OK`).
- **Notes:** No raw `pio` CLI executed; pre-existing dirty PA workspace files untouched.
