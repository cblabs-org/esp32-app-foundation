---
schema_version: 1
wo_id: WO-381.5
pr_id: PR-381
title: Update scripts/check_doc_cpp_samples.py and .github/workflows/ci.yml for WITH_DISPLAY_U8G2GL
  cut-over
complexity: standard
depends_on:
- WO-381.4
status: COMPLETED
allowed_files:
- scripts/check_doc_cpp_samples.py
- .github/workflows/ci.yml
forbidden_files:
- modules/
- platformio.ini
- hardware/
- src/
- sample-app/
- template-app/
- web/
- test/
- uidesign/
- docs/
required_skills:
- framework-expert
verification_command: python3 scripts/check_newlib_printf.py && python3 scripts/check_doc_cpp_samples.py
  && /usr/local/bin/python3 -m pytest scripts/tests/ && ruby -ryaml -e "YAML.load_file('.github/workflows/ci.yml')"
  && python3 -c "import pathlib, re; s = pathlib.Path('scripts/check_doc_cpp_samples.py').read_text();
  assert 'WITH_DISPLAY_U8G2GL' in s and 'U8G2GLDisplay.hpp' in s and not re.search(r'WITH_DISPLAY_U8G2(?!GL)',
  s); print('WO-381.5 checks passed')"
max_attempts: 5
max_structural_failures: 2
spec_hash: 3daa024418094f889fee6b1f4e80b068cb81af62674ceaa83db55e12e5375369
completion:
  receipt_id: null
  commit_sha: null
  files_modified:
  - scripts/check_doc_cpp_samples.py
  - .github/workflows/ci.yml
  verification_summary: Passed check_newlib_printf.py (0 violations), check_doc_cpp_samples.py (38 files, 224 blocks, 50 contracts PASSED, 40 samples PASSED, 134 SKIPPED, 0 FAILED), /usr/local/bin/python3 -m pytest scripts/tests/ (377 passed in 2.24s), ruby YAML.load_file('.github/workflows/ci.yml') (exit 0), and WO-381.5 regex/assertion check.
  decisions_made:
  - Added only the 2 actually failing legacy doc blocks to KNOWN_SPEC_EXEMPTIONS (docs/developer/custom-branding.md:178 and docs/developer/sample-app-walkthrough.md:602) pending PR-382 migration.
  - Kept docs/design_specification.md:959, docs/design_specification.md:1237, and docs/developer/using-optional-modules.md:155 unexempted because they define class IDisplayBoard standalone and compile cleanly as CONTRACT after removing #include "IDisplayBoard.hpp" and using ::IDisplayBoard.
  - Preserved all CI jobs, pathb_smoke, and check_firmware_size.py gates intact while bumping cache keys pio-native-v3->v4 and pio-fw-v3->v4 and adding esp32s3nano_ble_ota to root-s3nano.
  dead_ends: []
---

# WO-381.5 — Update scripts/check_doc_cpp_samples.py and .github/workflows/ci.yml for WITH_DISPLAY_U8G2GL cut-over

## 1. Role & Objective

Update `scripts/check_doc_cpp_samples.py` so doc C++ sample checking runs cleanly against `U8G2GLDisplay.hpp` and `WITH_DISPLAY_U8G2GL` (exempting only legacy `IDisplayBoard` doc blocks deferred to `PR-382` / protected `docs/design_specification.md`), and update `.github/workflows/ci.yml` cache keys and firmware matrix (`esp32s3nano_ble_ota` + `check_firmware_size.py`).

## 2. Strict Boundary Box & Constraints

- Modify **only** `scripts/check_doc_cpp_samples.py` and `.github/workflows/ci.yml`.
- Do **not** modify `docs/` (`PR-382` migrates `docs/developer/`).
- Do **not** drop or weaken any existing CI job, `check_firmware_size.py` gate (`--warn-pct 85 --fail-pct 98`), or Path B smoke build.
- Do **not** run branch/remote/PR git commands (`git checkout`, `git switch`, `git branch`, `git push`, `git merge`, `git rebase`, `gh *`).

## 3. Line-Item Instructions

1. **`scripts/check_doc_cpp_samples.py`:**
   - Update `BASE_PREAMBLE`:
     - Replace `#include "IDisplayBoard.hpp"` and `#include "U8G2Display.hpp"` with `#include "U8G2GLDisplay.hpp"` (keep `#include <U8g2lib.h>` and `#include "NativeU8G2DisplayType.h"`).
     - Remove `using ::IDisplayBoard;` from `synthesize_contract_candidate`.
   - Update `discover_include_paths`:
     - Add `.pio/libdeps/native/u8g2gl/src` and `uidesign/ssd1322-256x64/u8g2gl/generated`.
   - Update `build_compiler_cmd`:
     - Replace `"-DWITH_DISPLAY_U8G2"` with `"-DWITH_DISPLAY_U8G2GL"`.
   - Run `python3 scripts/check_doc_cpp_samples.py -v` and inspect any failures caused strictly by retired `IDisplayBoard` / `U8G2Display` doc blocks in `docs/design_specification.md` (protected) or `docs/developer/` (deferred to `PR-382`).
   - Add minimal, clearly commented entries in `KNOWN_SPEC_EXEMPTIONS` for ONLY the failing legacy `IDisplayBoard` / `U8G2Display` doc blocks (expected 5 blocks: `docs/design_specification.md` near lines 960 & 1238, `docs/developer/custom-branding.md` near 182, `docs/developer/sample-app-walkthrough.md` near 603, `docs/developer/using-optional-modules.md` near 156 — verify exact opening-fence `start_line` via `-v`; `PR-382` will migrate `docs/developer/` and remove those exemptions). Do **not** weaken interface signature checks or add blanket ignores!

2. **`.github/workflows/ci.yml`:**
   - Bump `pio-native-v3` → `pio-native-v4` and `pio-fw-v3` → `pio-fw-v4` cache keys so GitHub Actions refreshes caches with `u8g2gl#f1882b87f2130c83ea78afe9b7428ec49813d73a`.
   - Confirm `root-s3nano` builds `esp32s3nano esp32s3nano_ble esp32s3nano_ble_ota` (adding `esp32s3nano_ble_ota` if absent — check line 153!).
   - Confirm `pathb_smoke: true` step remains intact (`sed -i '/BOARD_HEADER/!s#\.\./#framework/#g' platformio.ini`).
   - Confirm `native-tests`, `lint-and-secrets`, `web-tests`, and `check_firmware_size.py` gates remain intact.
   - Validate YAML syntax via `ruby -ryaml -e "YAML.load_file('.github/workflows/ci.yml')"` (PyYAML is not installed in the host Python envs)..

## 4. Verification, Cryptographic Receipt & Issue Surfacing

- Run `python3 scripts/check_newlib_printf.py`, `python3 scripts/check_doc_cpp_samples.py`, `/usr/local/bin/python3 -m pytest scripts/tests/`, and `verification_command`.
- Stamp cryptographic receipt via `pa_wo_verify` (`path: "/Users/mcneillm/Documents/Projects/esp32-app-foundation"`, `wo_id: "WO-381.5"`) and fill `## Completion Report`.

## Completion Report
<!-- Written by the Tier 3 Worker at task completion -->

- **Status:** `COMPLETED` (no `pa wo verify` run and no git commit made, per caller instructions).
- **Files modified (strictly within `allowed_files`):**
  - `scripts/check_doc_cpp_samples.py`:
    - `BASE_PREAMBLE`: replaced `#include "IDisplayBoard.hpp"` and `#include "U8G2Display.hpp"` with `#include "U8G2GLDisplay.hpp"` (retained `#include <U8g2lib.h>` and `#include "NativeU8G2DisplayType.h"`).
    - `discover_include_paths`: added `.pio/libdeps/native/u8g2gl/src` and `uidesign/ssd1322-256x64/u8g2gl/generated`.
    - `build_compiler_cmd`: replaced `-DWITH_DISPLAY_U8G2` with `-DWITH_DISPLAY_U8G2GL`.
    - `synthesize_contract_candidate`: removed `using ::IDisplayBoard;`.
    - `KNOWN_SPEC_EXEMPTIONS`: added only the 2 actually failing legacy blocks discovered via `-v` (`docs/developer/custom-branding.md:178`, `docs/developer/sample-app-walkthrough.md:602`) pending `PR-382` migration. Note: `docs/design_specification.md:959`, `docs/design_specification.md:1237`, and `docs/developer/using-optional-modules.md:155` passed as standalone `CONTRACT` blocks and were not exempted.
  - `.github/workflows/ci.yml`:
    - Bumped cache keys/restore-keys `pio-native-v3` → `pio-native-v4` and `pio-fw-v3` → `pio-fw-v4`.
    - Added `esp32s3nano_ble_ota` to `root-s3nano` matrix entry (`envs: esp32s3nano esp32s3nano_ble esp32s3nano_ble_ota`).
    - Preserved `native-tests`, `lint-and-secrets`, `web-tests`, `pathb_smoke: true`, and `check_firmware_size.py` gates intact.
- **Verification (`WO-381.5` `verification_command`):**
  - `python3 scripts/check_newlib_printf.py`: `OK (0 violations)`
  - `python3 scripts/check_doc_cpp_samples.py`: `38 files, 224 blocks, 50 Contracts PASSED, 40 Samples PASSED, 134 SKIPPED, 0 FAILED (8.56s)`
  - `/usr/local/bin/python3 -m pytest scripts/tests/`: `377 passed in 2.24s`
  - `ruby -ryaml -e "YAML.load_file('.github/workflows/ci.yml')"`: exit 0
  - Regex/assertion check: `WO-381.5 checks passed`
- **Out-of-scope untouched:** `docs/`, unrelated dirty legacy PA files.
