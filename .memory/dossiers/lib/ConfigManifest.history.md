# lib/ConfigManifest (History)

## Invariants & contracts

### [docseed-14469a9d] After all multipart parts arrive, `finaliseSignedUpload()` requires a non-empty `.sig` field (HTTP `400` if missing when keyed) and runs `MbedTLSSignatureVerifier::verify()`. Invalid signatures call `Update.abort()` and return HTTP `403`. Valid signatures call `ConfigManifest::snapshotActiveToPrevious()`, `Update.end(true)`, emit `OTA_PROGRESS` (`complete = true`, `success = true`), return HTTP...
`invariant · kind: semantic · anchors: lib/ConfigManifest/ConfigManifest.hpp · source_doc: docs/developer/ota-update-system.md · evidence: doc:docs/developer/ota-update-system.md`

### [docseed-9927e8d2] `Upload: RSA-2048 verification PASSED` → `ConfigManifest::snapshotActiveToPrevious()` → `Update.end(true)` → `AUDIT_SYNC` → reboot after ~500 ms.
`invariant · kind: semantic · anchors: lib/ConfigManifest/ConfigManifest.hpp · source_doc: docs/developer/ota-e2e-test-plan.md · evidence: doc:docs/developer/ota-e2e-test-plan.md`

### [docseed-99795f3c] After all multipart parts arrive, `finaliseSignedUpload()` requires a non-empty `.sig` field (HTTP `400` if missing when keyed) and runs `MbedTLSSignatureVerifier::verify()`. Invalid signatures call `abortAndScrubInactiveSlot_()` (`Update.abort()` + erase sector 0 / first 4 KB of the inactive slot) and return HTTP `403`. Valid signatures call `ConfigManifest::snapshotActiveToPrevious()`, `recor...
`invariant · kind: semantic · anchors: lib/ConfigManifest/ConfigManifest.hpp · source_doc: docs/developer/ota-update-system.md · evidence: doc:docs/developer/ota-update-system.md`

### [docseed-b6e10423] Manifest fetched, signature verified, board asset matched, `ConfigManifest` snapshot saved.
`invariant · kind: semantic · anchors: lib/ConfigManifest/ConfigManifest.hpp · source_doc: docs/developer/ota-e2e-test-plan.md · evidence: doc:docs/developer/ota-e2e-test-plan.md`
