# lib/OTAManifest

## Invariants & contracts

### [docseed-345f87a1] **Parse manifest** — extract the channel entry for the device's configured channel, check `channel->securityVersion >= getStoredSecurityVersion()`, and select the asset matching `BOARD_ID`. Copy only the resolved asset fields out of the temporary `OTAManifest` scope before freeing it.
`invariant · kind: semantic · anchors: lib/OTAManifest/OTAManifest.hpp · source_doc: docs/developer/ota-update-system.md · evidence: doc:docs/developer/ota-update-system.md`

### [docseed-5070f5f9] **Fetch manifest** — allocate `OTAManifest` (`~10.2 KB`) on the heap inside a short-lived scope (`std::unique_ptr<OTAManifest>(new (std::nothrow) OTAManifest{})`) rather than on the 16 KB DRAM task stack, and download `manifest.json` from the learned URL (or fall back to the compiled-in URL; see [§4.1.2](#412-manifest-url-resilience)) using `FrameworkSecureClient` with `setCACert(OTA_CA_BUND...
`invariant · kind: semantic · anchors: lib/OTAManifest/OTAManifest.hpp, include/types/FrameworkSecureClient.hpp · source_doc: docs/developer/ota-update-system.md · evidence: doc:docs/developer/ota-update-system.md`

### [docseed-50c1059c] `[env:esp32s3nano_ble_ota]` in [`platformio.ini`](../../platformio.ini) compiles with `-DBOARD_ID="esp32s3nano_ble_ota"` (19 chars, within `OTAManifest`'s `kMaxBoardIdLen = 24` / 23-char payload limit), matching `--boards esp32s3nano_ble_ota` in `deploy_release.py`.
`invariant · kind: semantic · anchors: platformio.ini, lib/OTAManifest/OTAManifest.hpp · source_doc: docs/developer/ota-e2e-test-plan.md · evidence: doc:docs/developer/ota-e2e-test-plan.md`
