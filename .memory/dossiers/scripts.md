# scripts

## Invariants & contracts

### [docseed-0ddb39eb] **Tag before build** — when deploying a release, `deploy_release.py` ensures the tag exists on HEAD before building, so `inject_version.py` picks up the correct version
`invariant · kind: semantic · anchors: scripts/inject_version.py · source_doc: docs/developer/build-system.md · evidence: doc:docs/developer/build-system.md`

### [docseed-10c81fb5] **Sign & hash:** Signs each board binary (`openssl dgst -sha256 -sign <key>`) and generates `firmware-<board>.bin.sha256` using Python's built-in `hashlib.sha256` (`generate_manifest.sha256_file()`, cross-platform on macOS and Linux with no external `sha256sum` dependency).
`invariant · kind: semantic · anchors: scripts/deploy_release.py · source_doc: docs/developer/ota-update-system.md · evidence: doc:docs/developer/ota-update-system.md`

### [docseed-1aef5616] Always run a clean rebuild between version tags (handled automatically by `deploy_release.py --build`) so [`scripts/inject_version.py`](../../scripts/inject_version.py) regenerates `.pio/ota_project_ver.cmake` and `esp_app_desc_t.version` matches `BUILD_VERSION`.
`invariant · kind: semantic · anchors: scripts/inject_version.py, .pio/ota_project_ver.cmake, include/BUILD_VERSION.h · source_doc: docs/developer/ota-e2e-test-plan.md · evidence: doc:docs/developer/ota-e2e-test-plan.md`

### [docseed-203d02f6] **Post-tag hardware validation & deploy gate:** Per [Versioning Policy](../../.agents/rules/03-versioning.md) and the Release Audit Protocol, creating the `v1.0.0-beta.1` tag and executing `scripts/deploy_release.py` remain separate human-gated post-merge steps after validating the tagged beta build on representative hardware.
`invariant · kind: semantic · anchors: scripts/deploy_release.py · source_doc: docs/release-audits/v1.0.0-beta.1.md · evidence: doc:docs/release-audits/v1.0.0-beta.1.md`

### [docseed-241a84b0] If no exact tag exists, it falls back to `git describe --tags --abbrev=0 --match 'v*'` (nearest ancestor tag)
`invariant · kind: semantic · anchors: scripts/inject_version.py · source_doc: docs/developer/build-system.md · evidence: doc:docs/developer/build-system.md`

### [docseed-277a8cb2] **No** hardcoded version strings in source files.
`invariant · kind: semantic · anchors: scripts/inject_version.py · source_doc: docs/developer/versioning-policy.md · evidence: doc:docs/developer/versioning-policy.md`

### [docseed-36a45e38] `scripts/deploy_release.py` will mark these as `--prerelease` automatically.
`invariant · kind: semantic · anchors: scripts/deploy_release.py · source_doc: docs/developer/versioning-policy.md · evidence: doc:docs/developer/versioning-policy.md`

### [docseed-3c7afaf4] **Sign** — sign firmware binaries with your RSA-2048 private key
`invariant · kind: semantic · anchors: include/lwip_dhcp_tz_hooks.h, scripts/inject_version.py, scripts/deploy_release.py, modules · source_doc: docs/developer/build-system.md · evidence: doc:docs/developer/build-system.md`

### [docseed-465af23f] **Build** — compile firmware for all hardware environments
`invariant · kind: semantic · anchors: include/lwip_dhcp_tz_hooks.h, scripts/inject_version.py, scripts/deploy_release.py, modules · source_doc: docs/developer/build-system.md · evidence: doc:docs/developer/build-system.md`

### [docseed-4b3fb2d8] **`--private-key`** (required): Path to the local RSA-2048 private key PEM.
`invariant · kind: semantic · anchors: scripts/deploy_release.py · source_doc: docs/developer/ota-update-system.md · evidence: doc:docs/developer/ota-update-system.md`

### [docseed-63cc953c] **GitHub Release (`create_release`):** Creates the versioned GitHub Release (`gh release create`, passing `--prerelease` automatically for `dev`/`beta`/`rc` tags) and uploads `*.bin`, `*.bin.sig`, and `*.bin.sha256`.
`invariant · kind: semantic · anchors: scripts/deploy_release.py · source_doc: docs/developer/ota-update-system.md · evidence: doc:docs/developer/ota-update-system.md`

### [docseed-6b8abe2d] **Gate 2 — Tag on `HEAD` (`preflight_gates(..., check_clean=False, check_tag=True)`):** Verifies `git tag --points-at HEAD` contains `--tag` (deterministic across multi-tag `HEAD` commits).
`invariant · kind: semantic · anchors: scripts/deploy_release.py · source_doc: docs/developer/ota-update-system.md · evidence: doc:docs/developer/ota-update-system.md`

### [docseed-7c51b4e8] **Prerequisites check (`check_prerequisites`):** Verifies `gh`, `openssl`, the private key file, and `pio` (when `--build` is set).
`invariant · kind: semantic · anchors: scripts/deploy_release.py · source_doc: docs/developer/ota-update-system.md · evidence: doc:docs/developer/ota-update-system.md`

### [docseed-7cd218d6] **Arduino compatibility** — use familiar APIs like `Serial`, `WiFi`, `Wire` for rapid prototyping
`invariant · kind: semantic · anchors: include/lwip_dhcp_tz_hooks.h, scripts/inject_version.py, scripts/deploy_release.py, modules · source_doc: docs/developer/build-system.md · evidence: doc:docs/developer/build-system.md`

### [docseed-83bea622] **PSRAM configuration** — on S3 boards with QSPI PSRAM, ensure `CONFIG_SPIRAM_SUPPORT=y` and set `CONFIG_SPIRAM_MODE_QUAD=y`
`invariant · kind: semantic · anchors: include/lwip_dhcp_tz_hooks.h, scripts/inject_version.py, scripts/deploy_release.py, modules · source_doc: docs/developer/build-system.md · evidence: doc:docs/developer/build-system.md`

### [docseed-84525798] Each tag is parsed as SemVer: `vMAJOR.MINOR.PATCH[-CHANNEL.PRE_NUM]`
`invariant · kind: semantic · anchors: scripts/inject_version.py · source_doc: docs/developer/build-system.md · evidence: doc:docs/developer/build-system.md`

### [docseed-895d37dc] Synthesizes compilation candidates against real framework headers and verifies syntax, types, and method signatures.
`invariant · kind: semantic · anchors: scripts/check_doc_cpp_samples.py · source_doc: docs/README.md · evidence: doc:docs/README.md`

### [docseed-89a895d8] Respects skip annotations (`no-compile`, `skip-compile`, `pseudo-code`, `illustrative`, anti-pattern markers `❌`) for intentional non-compilable or illustrative fragments.
`invariant · kind: semantic · anchors: scripts/check_doc_cpp_samples.py · source_doc: docs/README.md · evidence: doc:docs/README.md`

### [docseed-8b1ed968] **`--repo`** / **`--releases-dir`** / **`--sign-only`** / **`--dry-run`**: Target GitHub repository slug, local git checkout for `manifest.json` (auto-detects `./releases/` if `.git` exists, else `.`), local sign+hash only without publishing, or dry-run preview.
`invariant · kind: semantic · anchors: scripts/deploy_release.py · source_doc: docs/developer/ota-update-system.md · evidence: doc:docs/developer/ota-update-system.md`

### [docseed-95ea1470] `scripts/portalBuilder.py` compiles them at build time into `<yourProject>/include/portal_assets/`, appends `<yourProject>/include` to SCons `CPPPATH`, and `WebServerManager` auto-registers the routes (after contributor routes) and advertises them on `GET /api/app`.
`invariant · kind: semantic · anchors: scripts/portalBuilder.py, modules/WebServer/WebServer.hpp · source_doc: docs/developer/extending-the-web-portal.md · evidence: doc:docs/developer/extending-the-web-portal.md`

### [docseed-997e117c] If multiple tags exist, the highest version is selected
`invariant · kind: semantic · anchors: scripts/inject_version.py · source_doc: docs/developer/build-system.md · evidence: doc:docs/developer/build-system.md`

### [docseed-9d3eb864] **Git-managed manifest (`update_manifest`):** Pulls `origin/main` in `releases_dir`, reads existing `manifest.json`, calls `generate_manifest.build_channel_entry()` to emit the channel entry with `securityVersion` and per-board `size` (bytes) + `sha256` hex digest on every asset, runs `apply_risk_floor()` (pruning invalid/sub-floor channels, promoting surviving channels when `new_ver > existing...
`invariant · kind: semantic · anchors: scripts/deploy_release.py · source_doc: docs/developer/ota-update-system.md · evidence: doc:docs/developer/ota-update-system.md`

### [docseed-9f385fec] Version is always derived from git tags at build time.
`invariant · kind: semantic · anchors: scripts/inject_version.py · source_doc: docs/developer/versioning-policy.md · evidence: doc:docs/developer/versioning-policy.md`

### [docseed-a80c664f] `--bump patch|minor|major` and `--target X.Y.Z` pick the core explicitly (human decisions).
`invariant · kind: semantic · anchors: scripts/next_version.py · source_doc: docs/developer/versioning-policy.md · evidence: doc:docs/developer/versioning-policy.md`

### [docseed-a96fa39a] `beta`, `rc` and stable promote the core of the newest beta-or-higher tag, moving to the next PATCH once that core has reached a higher channel.
`invariant · kind: semantic · anchors: scripts/next_version.py · source_doc: docs/developer/versioning-policy.md · evidence: doc:docs/developer/versioning-policy.md`

### [docseed-b03657e0] **TLS buffer sizes** — reduce `CONFIG_MBEDTLS_SSL_MAX_CONTENT_LEN` from 16KB to 4KB if you only need to connect to known servers with small payloads
`invariant · kind: semantic · anchors: include/lwip_dhcp_tz_hooks.h, scripts/inject_version.py, scripts/deploy_release.py, modules · source_doc: docs/developer/build-system.md · evidence: doc:docs/developer/build-system.md`

### [docseed-b36c5de0] A new tag always sorts **above every existing tag of the same or a higher channel** — it never produces a version regression.
`invariant · kind: semantic · anchors: scripts/next_version.py · source_doc: docs/developer/versioning-policy.md · evidence: doc:docs/developer/versioning-policy.md`

### [docseed-b5740a28] `--tag` creates `dev` or `beta` tags **within the current open series**; a `dev` tag that opens a new PATCH or a `beta` tag that starts a new beta series (`dev` → `beta` promotion or new PATCH, `beta.1`) needs `--new-series`, which agents pass only after the user approves. `rc`, `stable`, `MINOR` and `MAJOR` are always tagged by the user.
`invariant · kind: semantic · anchors: scripts/next_version.py · source_doc: docs/developer/versioning-policy.md · evidence: doc:docs/developer/versioning-policy.md`

### [docseed-baeee31f] **Disable unused components** — if your application is WiFi-only, disable Bluetooth (`CONFIG_BT_ENABLED=n`) to reclaim ~100KB+ of flash and RAM
`invariant · kind: semantic · anchors: include/lwip_dhcp_tz_hooks.h, scripts/inject_version.py, scripts/deploy_release.py, modules · source_doc: docs/developer/build-system.md · evidence: doc:docs/developer/build-system.md`

### [docseed-bbb6fb5f] **Gate 1 — Clean working tree (`preflight_gates(..., check_clean=True, check_tag=False)`):** Runs *first*, before mutating any git tags, so ESP-IDF's `git describe --dirty` never appends `-dirty` to `esp_app_desc_t.version`.
`invariant · kind: semantic · anchors: scripts/deploy_release.py · source_doc: docs/developer/ota-update-system.md · evidence: doc:docs/developer/ota-update-system.md`

### [docseed-c109e1e6] `dev` continues the newest dev series, or opens the next PATCH once that core already has a `beta`, `rc` or stable tag.
`invariant · kind: semantic · anchors: scripts/next_version.py · source_doc: docs/developer/versioning-policy.md · evidence: doc:docs/developer/versioning-policy.md`

### [docseed-c522fb8c] **No hardcoded version strings in source files** — all version information comes from the injected build flags
`invariant · kind: semantic · anchors: scripts/inject_version.py · source_doc: docs/developer/build-system.md · evidence: doc:docs/developer/build-system.md`

### [docseed-c83c8bab] **Tag synchronization (`ensure_tag_on_head`):** Creates or moves `--tag` onto `HEAD` and pushes it to `origin` before building so `scripts/inject_version.py` bakes the exact tag into `BUILD_VERSION` and `.pio/ota_project_ver.cmake` (`PROJECT_VER`).
`invariant · kind: semantic · anchors: scripts/inject_version.py, .pio/ota_project_ver.cmake, include/BUILD_VERSION.h · source_doc: docs/developer/ota-update-system.md · evidence: doc:docs/developer/ota-update-system.md`

### [docseed-e2cc3d03] **Adjust FreeRTOS tick rate** — `CONFIG_FREERTOS_HZ` (default 1000) can be lowered for battery applications
`invariant · kind: semantic · anchors: include/lwip_dhcp_tz_hooks.h, scripts/inject_version.py, scripts/deploy_release.py, modules · source_doc: docs/developer/build-system.md · evidence: doc:docs/developer/build-system.md`

### [docseed-e70018c3] **ESP-IDF access** — use low-level ESP-IDF APIs like `esp_ota_*`, `mbedtls_*`, FreeRTOS primitives (`xTaskCreate`, `xSemaphoreCreateMutex`), and `esp_log` for production features
`invariant · kind: semantic · anchors: include/lwip_dhcp_tz_hooks.h, scripts/inject_version.py, scripts/deploy_release.py, modules · source_doc: docs/developer/build-system.md · evidence: doc:docs/developer/build-system.md`

### [docseed-e9487a11] OTA requires **two** `app` partitions of equal size. A 2MB firmware requires at least 4MB of flash dedicated to app partitions alone. Keep compiled firmware below 2.0MB whenever possible.
`invariant · kind: semantic · anchors: include/lwip_dhcp_tz_hooks.h, scripts/inject_version.py, scripts/deploy_release.py, modules · source_doc: docs/developer/build-system.md · evidence: doc:docs/developer/build-system.md`

### [docseed-f2c4f180] **Tag** — create a SemVer git tag (see [Versioning Policy](../../.agents/rules/03-versioning.md))
`invariant · kind: semantic · anchors: include/lwip_dhcp_tz_hooks.h, scripts/inject_version.py, scripts/deploy_release.py, modules · source_doc: docs/developer/build-system.md · evidence: doc:docs/developer/build-system.md`

### [docseed-fa41780e] **`--tag`** (optional): Release tag (e.g., `v1.0.0`). When omitted, `resolve_tag()` runs `git tag --points-at HEAD` and deterministically selects the highest SemVer tag (handles multi-tag `HEAD` cleanly without `git describe` ambiguity).
`invariant · kind: semantic · anchors: scripts/deploy_release.py · source_doc: docs/developer/ota-update-system.md · evidence: doc:docs/developer/ota-update-system.md`

### [docseed-fda8a857] It reads all git tags pointing at `HEAD` using `git tag --points-at HEAD`
`invariant · kind: semantic · anchors: scripts/inject_version.py · source_doc: docs/developer/build-system.md · evidence: doc:docs/developer/build-system.md`

## Ruled out, failure signatures and gotchas

### [seed-1584e01d] Worker (sonnet) repeatedly parked itself while long first-time ESP-IDF builds
`ruled-out · kind: episodic · anchors: scripts/portalBuilder.py`

### [seed-bb6475bd] Sandbox restricted creating `test/test_unit/test_doc_lint/` for native tests.
`ruled-out · kind: episodic · anchors: scripts/doc_lint.py, docs/README.md, CONTRIBUTING.md, platformio.ini`

## Decisions

### [seed-1884e514] Helper is a free function in a new lightweight header (pre-agreed), not a
`decision · kind: episodic · anchors: scripts/portalBuilder.py`

### [seed-1d723fa3] Decided to skip creating a unit test in `test/test_unit/test_doc_lint/` because sandbox restrictions blocked file creation, and the live repo data provided a comprehensive test corpus.
`decision · kind: episodic · anchors: scripts/doc_lint.py, docs/README.md, CONTRIBUTING.md, platformio.ini`

### [seed-387bf339] Used precise regex word boundaries (`\b`) for the banned identifier checks to prevent accidental substring matches (e.g. `ESPAsyncWebServer` vs `AsyncWebServer`).
`decision · kind: episodic · anchors: scripts/doc_lint.py, docs/README.md, CONTRIBUTING.md, platformio.ini`

## Procedures / Recipes

### [docseed-08c8f77e] A dedicated release operator handles signing but does not have a full PlatformIO development environment.
`recipe · kind: procedural · anchors: scripts/deploy_release.py · source_doc: docs/developer/build-system.md · evidence: doc:docs/developer/build-system.md`

### [docseed-0f3fba80] Compliance or audit requirements demand that release binaries are built on a clean, reproducible, third-party environment.
`recipe · kind: procedural · anchors: scripts/deploy_release.py · source_doc: docs/developer/build-system.md · evidence: doc:docs/developer/build-system.md`

### [docseed-11266e6d] **`--local [--build]`** vs **`--run-id <id>`** (mutually exclusive): Use local `.pio/build/<board>/firmware.bin` artifacts (with optional clean `pio run -t clean && pio run` via `--build`) or download unsigned CI artifacts via `gh run download`.
`recipe · kind: procedural · anchors: scripts/deploy_release.py · source_doc: docs/developer/ota-update-system.md · evidence: doc:docs/developer/ota-update-system.md`

### [docseed-18a1e85d] Build times become prohibitive locally and offloading to GitHub runners becomes worthwhile. (`gh run list --limit 5`)
`recipe · kind: procedural · anchors: scripts/deploy_release.py · source_doc: docs/developer/build-system.md · evidence: doc:docs/developer/build-system.md`

### [docseed-3fba0428] 11.2 Stage 2: Local Release (`scripts/deploy_release.py`): `python3 scripts/deploy_release.py --local --build --private-key private_key.pem`
`recipe · kind: procedural · anchors: scripts/deploy_release.py · source_doc: docs/developer/ota-update-system.md · evidence: doc:docs/developer/ota-update-system.md`

### [docseed-88e555a0] Building the Filesystem Image: `pio run -e esp32dev --target buildfs`
`recipe · kind: procedural · anchors: include/lwip_dhcp_tz_hooks.h, scripts/inject_version.py, scripts/deploy_release.py, modules · source_doc: docs/developer/build-system.md · evidence: doc:docs/developer/build-system.md`

### [docseed-9f12a49c] Any device that misses the transitional release will still carry the old public key and will be unable to accept OTA updates signed with the new private key. Those devices must be **manually re-flashed via USB**. Ensure maximum fleet adoption of the transitional release before discarding the old private key.
`recipe · kind: procedural · anchors: scripts/generate_keys.sh, include/publicKey.hpp · source_doc: docs/developer/security.md · evidence: doc:docs/developer/security.md`

### [docseed-9fb2dd74] Step-by-step rotation procedure: `rm private_key.pem public_key.pem # remove old keys` (`git tag v1.2.4-transition # or whatever your next version is`) (`python3 scripts/deploy_release.py \`)
`recipe · kind: procedural · anchors: scripts/generate_keys.sh, include/publicKey.hpp · source_doc: docs/developer/security.md · evidence: doc:docs/developer/security.md`

### [docseed-c2016331] The script runs as a PlatformIO pre-build hook (via `extra_scripts`)
`recipe · kind: procedural · anchors: scripts/inject_version.py · source_doc: docs/developer/build-system.md · evidence: doc:docs/developer/build-system.md`

### [docseed-d774da58] **Deploy** — create a GitHub Release with signed binaries and manifest (`python3 scripts/deploy_release.py \`)
`recipe · kind: procedural · anchors: include/lwip_dhcp_tz_hooks.h, scripts/inject_version.py, scripts/deploy_release.py, modules · source_doc: docs/developer/build-system.md · evidence: doc:docs/developer/build-system.md`

### [docseed-dc8768d7] **Build / collect or download:** Runs clean per-board PlatformIO builds (`pio run -e <board> -t clean` then `pio run -e <board>`) when `--build` is used so CMake does not cache a stale `PROJECT_VER`, then stages `release/firmware-<board>.bin` (or downloads CI artifacts).
`recipe · kind: procedural · anchors: scripts/deploy_release.py · source_doc: docs/developer/ota-update-system.md · evidence: doc:docs/developer/ota-update-system.md`

### [docseed-eb041aa9] The `build.yml` GitHub Actions workflow has been removed from this repository. The local build and sign workflow (see above) is the canonical release path.
`recipe · kind: procedural · anchors: scripts/deploy_release.py · source_doc: docs/developer/build-system.md · evidence: doc:docs/developer/build-system.md`

### [docseed-f1b7675a] Keep a secure backup of the **old** private key until you are confident all deployed devices have received the transitional update. After that, the old key can be permanently deleted.
`recipe · kind: procedural · anchors: scripts/generate_keys.sh, include/publicKey.hpp · source_doc: docs/developer/security.md · evidence: doc:docs/developer/security.md`

### [docseed-f530e83a] Choosing the Next Tag — `scripts/next_version.py`: `python3 scripts/next_version.py --current # highest tag per channel + each channel's next tag`
`recipe · kind: procedural · anchors: scripts/next_version.py · source_doc: docs/developer/versioning-policy.md · evidence: doc:docs/developer/versioning-policy.md`

### [docseed-f661cb4d] Supports single-file checking: `python3 scripts/check_doc_cpp_samples.py docs/developer/creating-a-module.md`.
`recipe · kind: procedural · anchors: scripts/check_doc_cpp_samples.py · source_doc: docs/README.md · evidence: doc:docs/README.md`

### [docseed-f843b611] Cut, build, sign, and publish **Version B** interactively with [`scripts/deploy_release.py`](../../scripts/deploy_release.py) (or pass `--passphrase-env OTA_SIGN_PASS` when running via `key-manager` / session-cached env): (`python3 scripts/deploy_release.py \`)
`recipe · kind: procedural · anchors: scripts/deploy_release.py · source_doc: docs/developer/ota-e2e-test-plan.md · evidence: doc:docs/developer/ota-e2e-test-plan.md`

## Open issues

### [seed-2e367d70] **Shared output dir (`include/portal_assets/`) is cross-consumer global.**
`open-issue · kind: semantic · anchors: scripts/portalBuilder.py`

### [seed-a57ddbdd] Running the linter surfaces ~47 genuine findings in the existing documentation estate (e.g., `NATIVE_BUILD` lingering in developer guides, and a missing status banner in `docs/config-gate-design.md`). Left unmodified as they are outside the Strict Boundary Box.
`open-issue · kind: semantic · anchors: scripts/doc_lint.py, docs/README.md, CONTRIBUTING.md, platformio.ini`
