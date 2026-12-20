---
schema_version: 1
wo_id: WO-361.2
pr_id: PR-361
title: Add [env:esp32dev_ota] to platformio.ini and wire CI matrix + size gate
complexity: standard
depends_on:
- WO-361.1
status: COMPLETED
allowed_files:
- platformio.ini
- .github/workflows/ci.yml
forbidden_files:
- hardware/esp32dev/partitions.csv
- scripts/deploy_release.py
- scripts/check_firmware_size.py
required_skills:
- embedded-systems
- framework-expert
- pio-antigravity
verification_command: python3.13 -m pytest scripts/tests/test_deploy_release.py scripts/tests/test_check_firmware_size.py
max_attempts: 5
max_structural_failures: 2
spec_hash: 592a5abe9fffbd0d8048706328180fcc20c27d1110034b41999a0c6847b459ac
completion:
  commit_sha: 52400050519523bd64a5d6beaa4499346025693a
  receipt_id: null
  files_modified:
  - platformio.ini
  - .github/workflows/ci.yml
  verification_summary: 117 passed in 1.57s (python3.13 -m pytest scripts/tests/test_deploy_release.py scripts/tests/test_check_firmware_size.py -q); YAML OK; detect_board_id_from_platformio('esp32dev_ota') == 'esp32dev'; resolve_env_paths resolves hardware/esp32dev/partitions.csv; pa wo verify flagged untracked sibling PA files so receipt_id is null.
---

# WO-361.2 — Add `[env:esp32dev_ota]` to `platformio.ini` and wire CI matrix + size gate

## 1. Role & Objective

You are a Tier 3 Execution Worker (`pa-engineer`) implementing `WO-361.2` for `PR-361` (Issues `#361`, `#365`).
Add the official `[env:esp32dev_ota]` PlatformIO environment extending `[env:esp32dev]` with `-D WITH_OTA` and `OTAUpdateManager` (keeping `BOARD_ID=\"esp32dev\"` per the locked PR-361 Charter), add `esp32dev_ota` to the CI `root-esp32` firmware build matrix, and wire `scripts/check_firmware_size.py` into the CI `firmware-build` job as a non-breaking visibility step (warning > 85%, failing only > 98%).

## 2. Strict Boundary Box & Constraints

- **Allowed files:** `platformio.ini`, `.github/workflows/ci.yml`
- **Forbidden files:** `hardware/esp32dev/partitions.csv`, `scripts/deploy_release.py`, `scripts/check_firmware_size.py`, and anything outside `allowed_files`.
- **Charter constraint:** Do **NOT** modify `BOARD_ID` in `[env:esp32dev_ota]` — it **must** remain `-DBOARD_ID=\"esp32dev\"` (inherited from `env:esp32dev`) so manifest asset lookup matches `"esp32dev"` (length 8 < `kMaxBoardIdLen = 24`).
- **Do NOT touch `[platformio] default_envs`** — keep `default_envs = esp32dev, esp32s3nano` so `deploy_release.py` and existing defaults remain unchanged.
- **No `pio` CLI calls:** Per `.agents/rules/04-mcp-tooling.md`, do not run raw `pio` commands. The PA will run `pio_build(environment: "esp32dev_ota")` via MCP after this WO completes.
- **Follow git rules:** Never run `git push`, `git checkout`, `git switch`, `git branch`, `git rebase`, `git merge`, `gh pr *`, or `gh issue *`.
- **Python version note:** Use `python3.13 -m pytest ...`.

## 3. Line-Item Instructions

1. **`platformio.ini`:**
   - Immediately after `[env:esp32dev_ha]` (around line 86), add:
     ```ini
     ; ---------------------------------------------------------------------------
     ; esp32dev_ota — ESP-WROOM-32 with OTA enabled (keeps BOARD_ID="esp32dev")
     ; ---------------------------------------------------------------------------
     [env:esp32dev_ota]
     extends               = env:esp32dev
     build_flags           =
         ${env:esp32dev.build_flags}
         -D WITH_OTA
     lib_deps              =
         ${env:esp32dev.lib_deps}
         OTAUpdateManager
     ```
   - Verify no other existing environments (`esp32dev`, `esp32dev_ha`, `esp32s3nano`, `esp32s3nano_ble`, `esp32s3nano_ble_ota`, `crowpanel-128-rotary`, `native`, `native_ha`) are altered.

2. **`.github/workflows/ci.yml`:**
   - In job `firmware-build`, under `strategy.matrix.include`, update the `root-esp32` row:
     - Change `envs: esp32dev esp32dev_ha` to `envs: esp32dev esp32dev_ha esp32dev_ota`.
   - Immediately after the `Build firmware environments` step (and before `Path B standalone submodule consumer smoke build`), add:
     ```yaml
           - name: Check firmware app-slot size
             run: |
               set -uo pipefail
               rc=0
               for env in ${{ matrix.envs }}; do
                 python3 scripts/check_firmware_size.py \
                   --project-dir "${{ matrix.dir }}" \
                   --env "$env" \
                   --warn-pct 85 \
                   --fail-pct 98 \
                   --github-annotations || rc=$?
               done
               exit "$rc"
     ```
     (Accumulates `rc` so every env in the matrix row reports its size in CI logs even if an earlier env exceeds `--fail-pct`.)
   - Check indentation carefully so it matches sibling steps (`6` spaces for `- name:`).

3. **Validate syntax & invariants:**
   - Verify `.github/workflows/ci.yml` parses cleanly as YAML (using `python3.13 -c "import yaml, pathlib; yaml.safe_load(pathlib.Path('.github/workflows/ci.yml').read_text())"` if `pyyaml` is available, or `ruby -ryaml -e "YAML.load_file('.github/workflows/ci.yml')"` if not).
   - Verify `generate_manifest.detect_board_id_from_platformio('esp32dev_ota', 'platformio.ini')` returns `'esp32dev'` via `python3.13 -c "import sys; sys.path.insert(0, 'scripts'); import generate_manifest as gm; assert gm.detect_board_id_from_platformio('esp32dev_ota', 'platformio.ini') == 'esp32dev'; print('OK')"`.
   - Verify `python3.13 -c "import sys; sys.path.insert(0, 'scripts'); import check_firmware_size as cfs; from pathlib import Path; fw, pt = cfs.resolve_env_paths(Path('.'), 'esp32dev_ota'); print(fw, pt); assert pt.resolve() == Path('hardware/esp32dev/partitions.csv').resolve()"`.

## 4. Verification, Cryptographic Receipt & Issue Surfacing

1. Run: `python3.13 -m pytest scripts/tests/test_deploy_release.py scripts/tests/test_check_firmware_size.py -q`
2. Run the YAML parse check and the two `python3.13 -c` resolution checks from §3.3.
3. Commit only `platformio.ini` and `.github/workflows/ci.yml` on the current branch with message referencing `(WO-361.2, #361, #365)`.
4. Do **not** touch sibling untracked PA directories or pre-existing `.memory/` files. If `pa wo verify` flags untracked sibling PA files, record `receipt_id: null` honestly.
5. Update Part II of this `WORKORDER.md` (`status: COMPLETED`, `completion`, and `## Completion Report`) with exact commit SHA and verbatim verification outputs.

## Completion Report
<!-- Written by the Tier 3 Worker at task completion -->

- **Status:** `COMPLETED`
- **Implementation Commit SHA:** `52400050519523bd64a5d6beaa4499346025693a`
- **Receipt ID:** `null` (`pa wo verify WO-361.2` failed scope hygiene check due to pre-existing untracked sibling PA workspace files; left untouched per instructions)
- **Files Modified:**
  - `platformio.ini`
  - `.github/workflows/ci.yml`

### Changes Made

1. **`platformio.ini`:** Added `[env:esp32dev_ota]` immediately after `[env:esp32dev_ha]`, extending `env:esp32dev` with `-D WITH_OTA` and `OTAUpdateManager` while keeping `-DBOARD_ID=\"esp32dev\"` inherited and leaving `[platformio] default_envs` and all other environments untouched.
2. **`.github/workflows/ci.yml`:**
   - Updated `firmware-build` `strategy.matrix.include` `root-esp32` row `envs` from `esp32dev esp32dev_ha` to `esp32dev esp32dev_ha esp32dev_ota`.
   - Added `Check firmware app-slot size` step immediately after `Build firmware environments` running `python3 scripts/check_firmware_size.py --project-dir "${{ matrix.dir }}" --env "$env" --warn-pct 85 --fail-pct 98 --github-annotations` for each env in `matrix.envs`, accumulating `rc` so every env reports its size even if an earlier env fails.

### Verification Output (Verbatim)

Command: `python3.13 -m pytest scripts/tests/test_deploy_release.py scripts/tests/test_check_firmware_size.py -q` (exit `0`):

```text
........................................................................ [ 61%]
.............................................                            [100%]
117 passed in 1.57s
```

Command: `ruby -ryaml -e "YAML.load_file('.github/workflows/ci.yml'); puts 'YAML OK'"` (exit `0`):

```text
YAML OK
```

Command: `python3.13 -c "import sys; sys.path.insert(0, 'scripts'); import generate_manifest as gm; assert gm.detect_board_id_from_platformio('esp32dev_ota', 'platformio.ini') == 'esp32dev'; print('OK')"` (exit `0`):

```text
OK
```

Command: `python3.13 -c "import sys; sys.path.insert(0, 'scripts'); import check_firmware_size as cfs; from pathlib import Path; fw, pt = cfs.resolve_env_paths(Path('.'), 'esp32dev_ota'); print(fw, pt); assert pt.resolve() == Path('hardware/esp32dev/partitions.csv').resolve()"` (exit `0`):

```text
.pio/build/esp32dev_ota/firmware.bin /Users/mcneillm/Documents/Projects/esp32-app-foundation/hardware/esp32dev/partitions.csv
```

### `pa wo verify WO-361.2` Output

Command: `pa wo verify WO-361.2` (exit `1`):

```text
Error: Scope hygiene check failed for WO-361.2; modified or untracked files outside allowed_files: .agents/plugins/principal-architect-workspace/pr-361-esp32dev-size-gate-and-ota-profile/PROJECT.md, .agents/plugins/principal-architect-workspace/pr-361-esp32dev-size-gate-and-ota-profile/wo3-docs-lean-and-ota-channel/WORKORDER.md, .agents/plugins/principal-architect-workspace/pr-362-tickable-names-and-budgets/PROJECT.md, .agents/plugins/principal-architect-workspace/pr-363-dx-and-log-noise/PROJECT.md, .agents/plugins/principal-architect-workspace/programme-esp32dev-hardening/PROGRAM.md
```

No sibling PA files were modified, moved, or deleted. No `pio` CLI commands were executed.
