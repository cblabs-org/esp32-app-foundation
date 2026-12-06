---
schema_version: 1
pr_id: PR-335
github_pr: null
audit_round: 1
head_sha: 7e0edb219d7c23efd8b08e2844942dc5cf93f1d5
auditor_harness: antigravity
verdict: APPROVED
findings: []
---

<!-- pa:audit pr_id=PR-335 round=1 head_sha=7e0edb219d7c23efd8b08e2844942dc5cf93f1d5 verdict=APPROVED blocking=0 major=0 minor=0 -->

# Cold-Firewall Audit — PR-335 (Round 1)

**Audit Verdict:** APPROVED (0 blocking, 0 major, 0 minor)
**PR:** `PR-335` (`feat/pr-335-ota-release-tooling`, base: `feat/pr-334-ota-memory-headroom`)
**HEAD Audited:** `7e0edb219d7c23efd8b08e2844942dc5cf93f1d5`


## 1. Audit Scorecard

| Axis | Status | Assessment |
| :--- | :--- | :--- |
| `spec_alignment` | PASS | `scripts/deploy_release.py` and `scripts/generate_manifest.py` implement `--boards` (auto-detecting `[platformio] default_envs` from `platformio.ini`, fallback `esp32dev,esp32s3nano`), `--security-version` (auto-extracting `-DSECURITY_VERSION=N`, fallback `0`, propagated into manifest channel `securityVersion`), streaming Python `hashlib.sha256` (`generate_manifest.sha256_file()`) replacing external `sha256sum`, per-asset `size` + `sha256` emission in `build_channel_entry()`, split `preflight_gates()` ordering (`check_clean=True` before `ensure_tag_on_head()`, `check_tag=True` after), and deterministic multi-tag `HEAD` resolution via `git tag --points-at HEAD`. `scripts/tests/test_deploy_release.py` expands hermetic pytest coverage across all new flags and flows. `test/test_hardware/test_ota/test_ota.cpp` covers `PROJECT_VER`/`BUILD_VERSION` & `SECURITY_VERSION`, A/B OTA partitions, `OTADownloadEngine` contracts, heap-allocated `OTAManifest` (`size` + `sha256` + `rc`), hardware `MbedTLSSignatureVerifier`, DRAM/PSRAM headroom, and `#ifdef WITH_OTA` `OTAUpdateManager` contracts. `docs/developer/{ota-update-system,security,performance-guide}.md` and `CHANGELOG.md` (`[Unreleased]`) are synced cleanly. |
| `invariants` | PASS | Zero Newlib-nano printf violations (`check_newlib_printf.py`); `test/test_hardware/test_ota/test_ota.cpp` uses `%u` + `static_cast<unsigned>(...)` for all integer prints. Zero `std::function` members added. No live `deploy_release.py` execution or passphrase prompts occurred. `gitleaks` reports zero leaks in `test/test_hardware/test_ota` (only a test-only RSA-2048 public key PEM and precomputed signature bytes are embedded). Zero `sha256sum` subprocess dependency remains. Include boundaries (`lint_includes.py`), doc lint (`doc_lint.py`), and doc C++ samples (`check_doc_cpp_samples.py`) all pass cleanly. |
| `edge_cases` | PASS | Empty/whitespace `--boards` fails closed with exit `1` in both `deploy_release.py` (`resolve_boards`) and `generate_manifest.py` (`single` and `multi` modes). Negative `--security-version` fails closed (`< 0` -> exit `1`). Missing/unreadable `platformio.ini` or missing keys fall back safely to `DEFAULT_BOARDS` / `0`, and `-DSECURITY_VERSION=N` parsing ignores `;` / `#` comments and selects `max()` across sections. Missing binaries fail closed (`sys.exit(1)`) in `generate_hashes()` and live `update_manifest()`, while `update_manifest(..., dry_run=True)` previews cleanly even without staged binaries (`firmware_dir=None`) and emits `size`/`sha256` when staged. Multi-tag `HEAD` sorts deterministically by `(FirmwareVersion, tag_string)` descending in `resolve_tag()` and checks `tag in tags` in Gate 2. `test_ota.cpp` guards `OTAUpdateManager` with `#ifdef WITH_OTA` and exercises fail-closed `MbedTLSSignatureVerifier` paths (`nullptr`, malformed PEM, tampered payload, flipped signature bit) plus short-header / version-mismatch / malformed-SHA-256 guards. |
| `test_quality` | PASS | `scripts/tests/test_deploy_release.py` adds substantive, hermetic tests (61 cases in `test_deploy_release.py`, 220 total in `scripts/tests/`) using `tmp_path` and `monkeypatch` without vacuous assertions or live GitHub/key side effects. `test/test_hardware/test_ota/test_ota.cpp` uses real Unity assertions on ESP32-S3 hardware (`/dev/cu.usbmodem101`, `6/6` passed in `.pio-mcp-workspace/logs/test/test-2026-11-29T02-42-42-434Z-fcc25fdb.log`), and native OTA unit suites (`test_unit/test_ota*`) passed `101/101` in `.pio-mcp-workspace/logs/test/test-2026-11-29T02-43-40-689Z-b92df6fd.log`. |
| `scope_hygiene` | PASS | `git diff --name-only feat/pr-334-ota-memory-headroom..HEAD` contains 12 files: 8 repository files (`CHANGELOG.md`, `docs/developer/ota-update-system.md`, `docs/developer/performance-guide.md`, `docs/developer/security.md`, `scripts/deploy_release.py`, `scripts/generate_manifest.py`, `scripts/tests/test_deploy_release.py`, `test/test_hardware/test_ota/test_ota.cpp`) strictly within `charter.allowed_modules`, plus 4 PA workspace artifacts under `.agents/plugins/principal-architect-workspace/pr-335-ota-release-tooling/`. Zero exclusion-zone edits (`modules/U8G2Display/`, `modules/U8G2GLDisplay/`, `THIRD-PARTY-NOTICES.md`, `test/render/`, `docs/design_specification.md`, `README.md`). `git status --porcelain` is clean. |


## 2. Findings

No blocking, major, or minor findings.


## 3. Verification Floor & Artifact Evidence

### Directly Executed Read-Only Checks (`HEAD` = `7e0edb219d7c23efd8b08e2844942dc5cf93f1d5`)
- `python3 scripts/check_newlib_printf.py`: **PASSED** (`check_newlib_printf: OK (0 violations)`).
- `pytest scripts/tests/`: **PASSED** (`220 passed in 2.16s`).
- `python3 scripts/doc_lint.py`: **PASSED** (exit code `0`).
- `python3 scripts/check_doc_cpp_samples.py`: **PASSED** (`36` files scanned, `224` C++ blocks, `51` contracts passed, `42` samples passed, `131` skipped, `0 FAILED`).
- `python3 scripts/lint_includes.py`: **PASSED** (0 architectural boundary violations, 0 circular dependencies).
- `python3 scripts/run_web_tests.py`: **PASSED** (`[web-tests] All web tests passed (103 passed)`).
- `gitleaks detect --config .gitleaks.toml --no-git --source test/test_hardware/test_ota`: **PASSED** (`no leaks found`, scanned ~15.22 KB).
- `git status --porcelain`: **PASSED** (clean working tree, empty output).

### PIO Workspace Logs & Diff Inspection
- `git diff --stat feat/pr-334-ota-memory-headroom..HEAD`: 12 files changed (`1817` insertions, `180` deletions); all 8 repo files are inside `charter.allowed_modules`.
- Hardware Unity log (`.pio-mcp-workspace/logs/test/test-2026-11-29T02-42-42-434Z-fcc25fdb.log`): `esp32s3nano:test_hardware/test_ota` **6/6 PASSED** (`app_desc.version=1.0.0-beta.5` == `BUILD_VERSION`, `SECURITY_VERSION=1`, `running=app0 (0x010000)`, `next=app1 (0x410000, size=4194304)`, `sizeof(OTAManifest)=10216`, `DRAM free=353003 largest_block=253952`, `PSRAM free=8386192`).
- Native OTA GoogleTest log (`.pio-mcp-workspace/logs/test/test-2026-11-29T02-43-40-689Z-b92df6fd.log`): `test_unit/test_ota*` **101/101 PASSED** across `test_otaUpdateManager`, `test_ota_fail_closed`, `test_ota_download_engine`, `test_ota_channel`, `test_ota_manifest`, and `test_ota_verifier`.
- Firmware build & upload logs (`.pio-mcp-workspace/logs/build/build-2026-11-29T02-54-41-760Z-020fc8f9.log`, `.pio-mcp-workspace/logs/upload/upload-2026-11-29T02-56-47-527Z-3ffc0375.log`, `.pio-mcp-workspace/logs/serial/8b967d70-14f8-4455-abce-35c0c2847fd6.log`): `esp32s3nano` built (`RAM 18.6%`, `Flash 33.0%`), flashed cleanly to `/dev/cu.usbmodem101`, and booted on bench.
- Note on full native run (`.pio-mcp-workspace/logs/test/test-2026-11-29T02-52-04-334Z-b366f96d.log` and `test-2026-11-29T02-53-31-217Z-476c1775.log`): `1073/1075` passed (`test_homeassistant` skipped); pre-existing unrelated `RealDeviceCryptoTest.RejectsWrongKey` failure in `test/test_unit/test_deviceCrypto/test_deviceCrypto.cpp:292` (not touched by `PR-335`).
