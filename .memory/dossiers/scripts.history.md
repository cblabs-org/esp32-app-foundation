# scripts (History)

## Invariants & contracts

### [docseed-182ebbdc] Uploads/updates the `manifest-latest` fixed release with `manifest.json` + `manifest.json.sig`
`invariant · kind: semantic · anchors: scripts/deploy_release.py · source_doc: docs/developer/ota-update-system.md · evidence: doc:docs/developer/ota-update-system.md`

### [docseed-194038eb] Signs each board's firmware: `openssl dgst -sha256 -sign private_key.pem`
`invariant · kind: semantic · anchors: scripts/deploy_release.py · source_doc: docs/developer/ota-update-system.md · evidence: doc:docs/developer/ota-update-system.md`

### [docseed-1df9fb9c] Uploads versioned assets: `.bin`, `.bin.sig`, `.bin.sha256`
`invariant · kind: semantic · anchors: scripts/deploy_release.py · source_doc: docs/developer/ota-update-system.md · evidence: doc:docs/developer/ota-update-system.md`

### [docseed-8274a29d] **`scripts/deploy_release.py` compatibility:** `validate_board_ids()` (`scripts/deploy_release.py:565-603`, verified by `test_repo_platformio_board_ids_match_env_names`) enforces `compiled_id == board_env_name`. Because `[env:esp32dev_ota]` intentionally inherits `-DBOARD_ID="esp32dev"` so manifest asset lookup matches `"esp32dev"`, running `deploy_release.py --boards esp32dev_ota` currently ab...
`invariant · kind: semantic · anchors: scripts/deploy_release.py, scripts/deploy_release.py:565-603 · source_doc: docs/developer/ota-update-system.md · evidence: doc:docs/developer/ota-update-system.md`

### [docseed-84525798] Each tag is parsed as SemVer: `vMAJOR.MINOR.PATCH[-CHANNEL.PRE_NUM]`
`invariant · kind: semantic · anchors: scripts/inject_version.py · source_doc: docs/developer/build-system.md · evidence: doc:docs/developer/build-system.md`

### [docseed-918a0884] Creates the versioned GitHub Release: `gh release create <tag>`
`invariant · kind: semantic · anchors: scripts/deploy_release.py · source_doc: docs/developer/ota-update-system.md · evidence: doc:docs/developer/ota-update-system.md`

### [docseed-95ea1470] `scripts/portalBuilder.py` compiles them at build time into `<yourProject>/include/portal_assets/`, appends `<yourProject>/include` to SCons `CPPPATH`, and `WebServerManager` auto-registers the routes (after contributor routes) and advertises them on `GET /api/app`.
`invariant · kind: semantic · anchors: scripts/portalBuilder.py, modules/WebServer/WebServer.hpp · source_doc: docs/developer/extending-the-web-portal.md · evidence: doc:docs/developer/extending-the-web-portal.md`

### [docseed-adca8ee4] Generates `manifest.json` (v2 multi-channel schema) with absolute asset URLs
`contract · kind: semantic · anchors: scripts/deploy_release.py · source_doc: docs/developer/ota-update-system.md · evidence: doc:docs/developer/ota-update-system.md`

### [docseed-ebc533b4] Downloads CI artifacts: `gh run download <run-id>`
`invariant · kind: semantic · anchors: scripts/deploy_release.py · source_doc: docs/developer/ota-update-system.md · evidence: doc:docs/developer/ota-update-system.md`

### [docseed-fa816c0f] Signs the manifest: `openssl dgst -sha256 -sign private_key.pem manifest.json`
`invariant · kind: semantic · anchors: scripts/deploy_release.py · source_doc: docs/developer/ota-update-system.md · evidence: doc:docs/developer/ota-update-system.md`

## Procedures / Recipes

### [docseed-97e7e6b6] 11.2 Stage 2: Local Release: `python scripts/deploy_release.py --tag v1.0.0`
`recipe · kind: procedural · anchors: scripts/deploy_release.py · source_doc: docs/developer/ota-update-system.md · evidence: doc:docs/developer/ota-update-system.md`

### [docseed-ebe281b4] Cut, build, sign, and publish **Version B** interactively with [`scripts/deploy_release.py`](../../scripts/deploy_release.py): (`python3 scripts/deploy_release.py \`)
`recipe · kind: procedural · anchors: scripts/deploy_release.py · source_doc: docs/developer/ota-e2e-test-plan.md · evidence: doc:docs/developer/ota-e2e-test-plan.md`
