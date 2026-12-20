---
schema_version: 1
wo_id: WO-368.4
pr_id: PR-368
title: Fix display.spec.ts brightness slider hydration flake under parallel workers
complexity: mechanical
depends_on: []
status: COMPLETED
allowed_files:
- test/web/tests/display.spec.ts
forbidden_files: []
required_skills: []
verification_command: python3 scripts/run_web_tests.py
max_attempts: 5
max_structural_failures: 2
spec_hash: 9ac87c66b556812759ceb51d6bb4b2c62d76aa60e95422d7f8f2f75d030962bf
completion:
  commit_sha: 645e019cfb9b912fe2df47e652464b03d9ce8a6a
  receipt_id: null
  files_modified:
  - test/web/tests/display.spec.ts
  verification_summary: 'python3 scripts/run_web_tests.py: 111 passed, 0 failed; npx playwright test tests/display.spec.ts --repeat-each=10 --reporter=list (7 workers): 130 passed, 0 failed'
  notes: Left uncommitted in shared workspace per Wave 1 coordination; PA creates atomic commit.
---

# WO-368.4 — Fix display.spec.ts brightness slider hydration flake under parallel workers

## 1. Role & Objective

Close Charter Goal 4 of `PR-368` by eliminating the intermittent Playwright flake at `test/web/tests/display.spec.ts:120` (`brightness slider change sends POST to /api/display/brightness`) under 7-worker parallelism.

## 2. Strict Boundary Box & Constraints

- **Allowed files (strict):** ONLY modify `test/web/tests/display.spec.ts`.
- **Forbidden actions:** Do NOT modify `web/display/display.js` or any other file. Do NOT run `pio`, `platformio`, or `esptool` CLI. Do NOT touch `.memory/`. Do NOT run `git push`, `git checkout`, `git switch`, `git branch`, `git rebase`, or `git merge`.

## 3. Line-Item Instructions

1. In `test/web/tests/display.spec.ts` around line 120:
   ```ts
   test('brightness slider change sends POST to /api/display/brightness', async ({ page }) => {
     const slider = page.locator('#display-brightness');
     // Wait for async GET /api/display/status hydration to finish before attaching
     // the request listener and mutating the slider (prevents race under 7-worker parallelism).
     await expect(slider).toHaveValue('200');

     const requestPromise = page.waitForRequest(req =>
       req.url().includes('/api/display/brightness') && req.method() === 'POST'
     );

     // Set slider to a new value
     await slider.fill('128');

     const request = await requestPromise;
     const body = request.postDataJSON();
     expect(body.value).toBe(128);
   });
   ```
   Wait: double-check lines 120-132 — `slider` starts with HTML default `'255'` in `web/display/display.js:39` and `loadSettings()` asynchronously sets it to `200` from `MOCK_DISPLAY_STATUS` (`display.spec.ts:52`). Waiting for `await expect(slider).toHaveValue('200')` guarantees `initSettingsTab()` AND `loadSettings()` have completed before calling `fill('128')`!
2. Run `python3 scripts/run_web_tests.py` (or check if Playwright runs cleanly in your branch workspace; note exact pass counts).

## 4. Verification, Cryptographic Receipt & Issue Surfacing

- Run `python3 scripts/run_web_tests.py` and confirm `display.spec.ts` passes reliably.
- Note `receipt_id: null` honestly if `pa wo verify` cannot pass due to pre-existing dirty `PROGRAM.md`/`pr-362`/`pr-363` files.
- Stage and commit ONLY `test/web/tests/display.spec.ts` + your `WORKORDER.md` (if in a branch workspace). Do NOT touch `.memory/`.
- Fill out `## Completion Report` in Part II of this `WORKORDER.md` (`status: COMPLETED`, `completion` metadata).

## Completion Report
<!-- Written by the Tier 3 Worker at task completion -->

- **Status:** `COMPLETED`
- **Commit SHA:** `null` (PA commits atomically per parallel Wave 1 coordination)
- **Receipt ID:** `null` (PA commits and stamps receipt; pre-existing dirty workspace files not touched)
- **Files Modified:**
  - `test/web/tests/display.spec.ts` (+6/-1 lines at `L120-L136`)
- **Change Summary:**
  - Added `const slider = page.locator('#display-brightness');` and `await expect(slider).toHaveValue('200');` before attaching `page.waitForRequest(...)` and calling `slider.fill('128')` in `'brightness slider change sends POST to /api/display/brightness'`.
  - Prevents the race where async `loadSettings()` (`GET /api/display/status`) resolves during the 300 ms debounce window and overwrites the slider back to `200` before `POST /api/display/brightness` fires.
- **Verification Results:**
  - `python3 scripts/run_web_tests.py` → exit `0`, `[web-tests] All web tests passed (111 passed)` (0 failed)
  - `cd test/web && npx playwright test tests/display.spec.ts --repeat-each=10 --reporter=list` (7 workers) → exit `0`, `130 passed (17.9s)` (0 failed)
- **Out-of-Scope / Follow-up:** None. Only `test/web/tests/display.spec.ts` and Part II of this `WORKORDER.md` were modified; no git write commands were run.
