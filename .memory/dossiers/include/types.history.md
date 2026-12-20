# include/types (History)

## Invariants & contracts

### [docseed-0d0d0c2f] `/api/ota/upload` without `.sig` returns **HTTP `400`** (NOT `413`), body contains `"Signature file required"`, calls `Update.abort()`, writes `OtaBootResult`, and reboots back to `BootMode::Normal`.
`invariant · kind: semantic · anchors: include/types/BootMode.hpp · source_doc: docs/developer/ota-e2e-test-plan.md · evidence: doc:docs/developer/ota-e2e-test-plan.md`

### [docseed-2154f2f8] **Normal-Boot Upload Gate (`HTTP 409`):** `BootMode::Normal` never erases or writes flash partitions. Calling `POST /api/ota/upload` directly in `BootMode::Normal` drains the multipart stream cleanly without calling `Update.begin()` and returns **HTTP `409 Conflict`**:
`invariant · kind: semantic · anchors: include/types/BootMode.hpp · source_doc: docs/developer/ota-update-system.md · evidence: doc:docs/developer/ota-update-system.md`

### [docseed-5b892141] `FrameworkConfig.otaManifestUrl` points to your `manifest-latest` release
`invariant · kind: semantic · anchors: include/types/FrameworkConfig.hpp · source_doc: docs/developer/ota-update-system.md · evidence: doc:docs/developer/ota-update-system.md`

### [docseed-bb385a0a] **Allocate HTTPS client** — `FrameworkSecureClient` on the heap (`std::unique_ptr<FrameworkSecureClient>`) configured with `useDefaultCertBundle()` (ESP-IDF root CA bundle)
`invariant · kind: semantic · anchors: include/types/FrameworkSecureClient.hpp · source_doc: docs/developer/ota-update-system.md · evidence: doc:docs/developer/ota-update-system.md`

## Ruled out, failure signatures and gotchas

### [docseed-4f3e6e22] After reconnect in `BootMode::Normal`, `GET /api/ota` reports `otaMaintenanceMode: false` and `lastError: "Signature file required"`, and `GET /api/ble/status` confirms BLE returned to `Active` / advertising. (`curl -i -X POST http://$DEVICE_IP/api/ota -H 'Content-Type: application/json' -d '{"action":"prepareUpload"}'`)
`failure-signature · kind: procedural · anchors: include/types/BootMode.hpp · source_doc: docs/developer/ota-e2e-test-plan.md · evidence: doc:docs/developer/ota-e2e-test-plan.md`

### [docseed-63cba5a3] **Pass Criteria:** Device automatically writes `OtaBootResult(UploadTimeout)`, flushes `AUDIT_SYNC`, and reboots back to `BootMode::Normal` with BLE `Active` and `GET /api/ota` showing `lastError: "OTA upload window expired without upload"`.
`failure-signature · kind: procedural · anchors: include/types/BootMode.hpp · source_doc: docs/developer/ota-e2e-test-plan.md · evidence: doc:docs/developer/ota-e2e-test-plan.md`
