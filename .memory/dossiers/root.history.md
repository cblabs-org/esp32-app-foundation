# root (History)

## Invariants & contracts

### [docseed-09d4708b] Agents MAY run `deploy_release.py` for `dev` tags autonomously (same autonomy as tag creation). Beta/stable deploys still require user approval.
`invariant · kind: semantic · anchors: .agents/rules/03-versioning.md · source_doc: docs/developer/versioning-policy.md · evidence: doc:docs/developer/versioning-policy.md`

### [docseed-1f32208f] **Version comparison** — compare the manifest channel version against the running firmware version (or allow implicit downgrade when `_channel != _lastCheckedChannel`). If no update, stop here (2 HTTP requests total).
`invariant · kind: semantic · anchors: .github/workflows/ci.yml · source_doc: docs/developer/ota-update-system.md · evidence: doc:docs/developer/ota-update-system.md`

### [docseed-253cbf1d] **Config snapshot** — `snapshotActiveToPrevious()` (see [§9. Config Lifecycle](#9-config-lifecycle))
`invariant · kind: semantic · anchors: .github/workflows/ci.yml · source_doc: docs/developer/ota-update-system.md · evidence: doc:docs/developer/ota-update-system.md`

### [docseed-3a74e62e] **Upload lifecycle & fail-closed checks:**
`invariant · kind: semantic · anchors: .github/workflows/ci.yml · source_doc: docs/developer/ota-update-system.md · evidence: doc:docs/developer/ota-update-system.md`

### [docseed-6b934bc8] **Confirm Install:** The portal renders `#ota-available-panel` with version, release notes link (when configured), channel, security version, size, and **Confirm Install**, which dispatches `POST /api/ota` (`{"action": "install"}`) to run `performUpdate()`. Direct one-step updates (`checkGithub` and `ota_trigger_update`) remain supported.
`invariant · kind: semantic · anchors: .github/workflows/ci.yml · source_doc: docs/developer/ota-update-system.md · evidence: doc:docs/developer/ota-update-system.md`

### [docseed-7b590055] Waits for `DeepStackExecutor::awaitAllIdle()`, emits `ApplicationEvents::OTA_PREPARING` (`preparing = true`), calls `Update.begin(UPDATE_SIZE_UNKNOWN)`, and streams chunks simultaneously into `MbedTLSSignatureVerifier::update()` and `Update.write()` while publishing progress every `>= 64 KB`.
`invariant · kind: semantic · anchors: .github/workflows/ci.yml · source_doc: docs/developer/ota-update-system.md · evidence: doc:docs/developer/ota-update-system.md`

### [docseed-88a4d1a9] **Fetch `.sig`** (Gate 2) — download the firmware signature file from the absolute URL in the manifest
`invariant · kind: semantic · anchors: .github/workflows/ci.yml · source_doc: docs/developer/ota-update-system.md · evidence: doc:docs/developer/ota-update-system.md`

### [docseed-a1dd30a6] Dev tags ARE published as GitHub pre-releases via `deploy_release.py` so that devices on the `dev` OTA channel can receive in-flight builds.
`invariant · kind: semantic · anchors: .agents/rules/03-versioning.md · source_doc: docs/developer/versioning-policy.md · evidence: doc:docs/developer/versioning-policy.md`

### [docseed-aa587918] **Init verifier** — load the RSA public key into `MbedTLSSignatureVerifier`
`invariant · kind: semantic · anchors: .github/workflows/ci.yml · source_doc: docs/developer/ota-update-system.md · evidence: doc:docs/developer/ota-update-system.md`

### [docseed-b7a22694] `PATCH` should be the *next* unreleased patch number (i.e. current stable patch + 1).
`invariant · kind: semantic · anchors: .agents/rules/03-versioning.md · source_doc: docs/developer/versioning-policy.md · evidence: doc:docs/developer/versioning-policy.md`

### [docseed-d636e458] **Post-boot blessing check:** On boot, `markAppValid()` calls `checkSecurityVersion()`, which fails closed (`false`) if compiled `SECURITY_VERSION < stored`, refuses to bless the image, and triggers `rollbackFirmware()`.
`invariant · kind: semantic · anchors: .github/workflows/ci.yml · source_doc: docs/developer/ota-update-system.md · evidence: doc:docs/developer/ota-update-system.md`

### [docseed-db04e088] Calls `Update.begin(UPDATE_SIZE_UNKNOWN)` and streams chunks simultaneously into `MbedTLSSignatureVerifier::update()` and `Update.write()` while publishing `ota.progress` every `>= 64 KB` and resetting the `120 s` idle window (`OTA_MAINT_UPLOAD_WINDOW_MS`) and `30 s` chunk-stall timer.
`invariant · kind: semantic · anchors: .github/workflows/ci.yml · source_doc: docs/developer/ota-update-system.md · evidence: doc:docs/developer/ota-update-system.md`

### [docseed-e1a5c50b] **Guard checks** — firmware updates enabled? `otaManifestUrl` (compiled-in or learned) configured?
`invariant · kind: semantic · anchors: .github/workflows/ci.yml · source_doc: docs/developer/ota-update-system.md · evidence: doc:docs/developer/ota-update-system.md`

### [docseed-e9eda339] **Finalise and reboot** — persist `_lastCheckedChannel` if changed, wait 2 seconds for EventBus event propagation, execute `_preRebootHook` if set, and call `ESP.restart()`
`invariant · kind: semantic · anchors: .github/workflows/ci.yml · source_doc: docs/developer/ota-update-system.md · evidence: doc:docs/developer/ota-update-system.md`

### [docseed-f5d8f831] Rejects concurrent OTA activity with HTTP `409` (`_uploadConflict`).
`invariant · kind: semantic · anchors: .github/workflows/ci.yml · source_doc: docs/developer/ota-update-system.md · evidence: doc:docs/developer/ota-update-system.md`

### [docseed-fadcb85a] **Check (`checkForUpdate()`):** Fetches and verifies `manifest.json` + `manifest.json.sig`, checks anti-rollback `securityVersion`, compares SemVer (plus implicit channel changes), and verifies a `BOARD_ID` asset exists. If an update is available, it populates `AvailableUpdateInfo` (`version`, `channel`, `securityVersion`, `size`, `releaseNotesUrl`) and returns to `OTAState::Idle` without start...
`invariant · kind: semantic · anchors: .github/workflows/ci.yml · source_doc: docs/developer/ota-update-system.md · evidence: doc:docs/developer/ota-update-system.md`

### [docseed-ffb6eb08] After all multipart parts arrive, `finaliseSignedUpload()` requires a non-empty `.sig` field (HTTP `400` if missing when keyed) and runs `MbedTLSSignatureVerifier::verify()`. Invalid signatures call `Update.abort()`, publish `OTA_PREPARING` (`preparing = false`), and return HTTP `403`. Valid signatures snapshot Active→Previous config, call `Update.end(true)`, emit `OTA_PROGRESS` (`complete =...
`invariant · kind: semantic · anchors: .github/workflows/ci.yml · source_doc: docs/developer/ota-update-system.md · evidence: doc:docs/developer/ota-update-system.md`

## Ruled out, failure signatures and gotchas

### [docseed-00ab0068] **Clean retry reset:** At `index == 0` of a subsequent upload, `handleSignedUpload()` resets `_uploadAborted`, `_uploadLastReportedBytes`, and any prior `OTAState::Error` / stale `Update` session before checking `_uploadAborted`, so one rejected upload never permanently bricks subsequent retries.
`failure-signature · kind: procedural · anchors: .github/workflows/ci.yml · source_doc: docs/developer/ota-update-system.md · evidence: doc:docs/developer/ota-update-system.md`

### [docseed-0727ac95] **Manual Bypass:** Explicit user/agent actions (`checkForUpdate()`, `performUpdate()`, `POST /api/ota/check`, `POST /api/ota` `install`/`checkGithub`, `handleSignedUpload()`, `ota_check_now`, `ota_trigger_update`) bypass the deferral callback.
`failure-signature · kind: procedural · anchors: .github/workflows/ci.yml · source_doc: docs/developer/ota-update-system.md · evidence: doc:docs/developer/ota-update-system.md`

### [docseed-1f3e4813] Consulted in `tick()` before automatic boot and daily scheduled checks, and again inside `performUpdateTask()` immediately before starting download/flash on automatic tasks.
`failure-signature · kind: procedural · anchors: .github/workflows/ci.yml · source_doc: docs/developer/ota-update-system.md · evidence: doc:docs/developer/ota-update-system.md`

### [docseed-95c4fdb0] Validates the ESP32 `0xE9` magic byte on the first firmware chunk (HTTP `400` on mismatch).
`failure-signature · kind: procedural · anchors: .github/workflows/ci.yml · source_doc: docs/developer/ota-update-system.md · evidence: doc:docs/developer/ota-update-system.md`

### [docseed-9bceeac4] **Scheduled-Check Error Recovery:** `tick()` permits automatic boot and daily checks from both `OTAState::Idle` and `OTAState::Error`, clearing `_lastOtaError` when a scheduled check fires so a transient network or download failure never permanently wedges future daily checks.
`failure-signature · kind: procedural · anchors: .github/workflows/ci.yml · source_doc: docs/developer/ota-update-system.md · evidence: doc:docs/developer/ota-update-system.md`

### [docseed-93f89f73] **Warning:** Incrementing `SECURITY_VERSION` is a **one-way operation**. Once devices update past this barrier, they cannot be rolled back to any firmware with a lower security version — even via the web portal rollback button.
`gotcha · kind: semantic · anchors: platformio.ini · source_doc: docs/developer/ota-update-system.md · evidence: doc:docs/developer/ota-update-system.md`

## Procedures / Recipes

### [docseed-1333944f] Tier 2 — Beta (`-beta.N`): `git tag v0.1.4-beta.1 && git push origin v0.1.4-beta.1`
`recipe · kind: procedural · anchors: .agents/rules/03-versioning.md · source_doc: docs/developer/versioning-policy.md · evidence: doc:docs/developer/versioning-policy.md`
