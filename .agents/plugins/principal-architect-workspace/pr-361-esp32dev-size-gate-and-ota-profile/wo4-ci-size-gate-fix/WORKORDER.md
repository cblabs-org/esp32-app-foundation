---
schema_version: 1
wo_id: WO-361.4
pr_id: PR-361
title: Run check_firmware_size.py inside CI build loop and cap esp32dev_all_on fail
  threshold at 100%
complexity: standard
depends_on: []
status: COMPLETED
allowed_files:
- .github/workflows/ci.yml
forbidden_files: []
required_skills:
- embedded-systems
verification_command: ruby -ryaml -e "YAML.load_file('.github/workflows/ci.yml');
  puts 'YAML OK'"
max_attempts: 5
max_structural_failures: 2
spec_hash: 13ffeed2bcd60b87f213de271cf53ca02540d7e0bb728076b42b2873214cb4c0
completion:
  status: COMPLETED
  attempt_num: 1
  receipt_id: null
  commit_sha: null
  files_modified:
  - .github/workflows/ci.yml
  verification_summary: ruby -ryaml -e "YAML.load_file('.github/workflows/ci.yml'); puts 'YAML OK'" exited 0 (YAML OK). No commit or push performed per caller instructions.
  out_of_scope_findings: []
  escalation_request: null
  decisions_made: []
  dead_ends: []
---

# WO-361.4 — Fix CI App-Slot Size Gate Loop & `esp32dev_all_on` Threshold

## 1. Role & Objective
Fix the 5 failing Firmware Build CI jobs observed on PR #373 (run `50643655364`):
1. In `.github/workflows/ci.yml` (lines 191–212), merge `Build firmware environments` and `Check firmware app-slot size` into a single step and loop so `scripts/check_firmware_size.py` runs immediately after each `pio run -d "${{ matrix.dir }}" -e "$env"` (subsequent `pio run` invocations remove earlier envs' `firmware.bin`, causing exit code 2).
2. For the compile-only all-flags env `esp32dev_all_on` (which hits `98.9%`, `16.2 KB` free in `sample-app`), set `fail_pct=100` (keeping `--warn-pct 85` so warnings still annotate) while keeping strict `fail_pct=98` for all other environments.

Exact replacement block:
```yaml
      - name: Build firmware environments and check app-slot size
        env:
          SKIP_WEB_TESTS: "1"
        run: |
          set -euo pipefail
          for env in ${{ matrix.envs }}; do
            pio run -d "${{ matrix.dir }}" -e "$env"
            # Run the size check immediately after each build because subsequent
            # pio run invocations can drop earlier envs' firmware.bin artifacts.
            # Compile-only all-flags env (esp32dev_all_on) exceeds 98% on 1.5 MiB
            # slots (sample-app: 98.9%, 16.2 KB free) — warn at 85%, fail > 100%.
            fail_pct=98
            if [ "$env" = "esp32dev_all_on" ]; then
              fail_pct=100
            fi
            python3 scripts/check_firmware_size.py \
              --project-dir "${{ matrix.dir }}" \
              --env "$env" \
              --warn-pct 85 \
              --fail-pct "$fail_pct" \
              --github-annotations
          done
```

## 2. Strict Boundary Box & Constraints
- Allowed files: `.github/workflows/ci.yml` only.
- Verify YAML with `ruby -ryaml -e "YAML.load_file('.github/workflows/ci.yml'); puts 'YAML OK'"`.
- Update Part II (`status: COMPLETED`, `completion` including `status: COMPLETED`) of this `WORKORDER.md` when done. Do NOT run `git commit` or `git push`.

## Completion Report
- Merged `Build firmware environments` and `Check firmware app-slot size` in [.github/workflows/ci.yml](file:///Users/mcneillm/Documents/Projects/esp32-app-foundation/.github/workflows/ci.yml#L191-L212) into a single step and loop so `scripts/check_firmware_size.py` runs immediately after each `pio run -d "${{ matrix.dir }}" -e "$env"`.
- Configured `fail_pct=100` for `esp32dev_all_on` and `fail_pct=98` for all other environments, keeping `--warn-pct 85` and `--github-annotations` for all environments.
- Verification: `ruby -ryaml -e "YAML.load_file('.github/workflows/ci.yml'); puts 'YAML OK'"` exited 0 (`YAML OK`).
- Did not run `git commit` or `git push`.
