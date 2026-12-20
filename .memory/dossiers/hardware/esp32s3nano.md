# hardware/esp32s3nano

## Invariants & contracts

### [docseed-05b671cc] **Pass Criteria:** Returns **HTTP `409`** (manual rollback requires a verified `"ota_rollback"` NVS predecessor snapshot — `sha256`, `project_name`, security version, and `esp_image_verify` + `0xE9` header magic — so even a stale or incompatible image left in `app1` after a USB reflash is rejected with `409`).
`invariant · kind: semantic · anchors: hardware/esp32s3nano/partitions.csv, sdkconfig.defaults · source_doc: docs/developer/ota-e2e-test-plan.md · evidence: doc:docs/developer/ota-e2e-test-plan.md`

### [docseed-1858a2a6] `ota_running_partition == "app0"` and `firmware_version == "<Version A>"`.
`invariant · kind: semantic · anchors: hardware/esp32s3nano/partitions.csv, sdkconfig.defaults · source_doc: docs/developer/ota-e2e-test-plan.md · evidence: doc:docs/developer/ota-e2e-test-plan.md`

### [docseed-1aadf235] **USB-flash Version A** (built from the initial release tag) into `app0` and start a **continuous serial monitor** at `115200` baud (keep logging across every reboot for the entire session).
`invariant · kind: semantic · anchors: hardware/esp32s3nano/partitions.csv, sdkconfig.defaults · source_doc: docs/developer/ota-e2e-test-plan.md · evidence: doc:docs/developer/ota-e2e-test-plan.md`

### [docseed-48bbfc21] `POST /api/ota {"action":"status"}` reports `state: "idle"`, `boardId: "esp32s3nano_ble_ota"`, `otaMaintenanceMode: false`, `otaBootIntent: "none"`, `dram_free_bytes`, and `dram_max_alloc_bytes`.
`invariant · kind: semantic · anchors: hardware/esp32s3nano/partitions.csv, sdkconfig.defaults · source_doc: docs/developer/ota-e2e-test-plan.md · evidence: doc:docs/developer/ota-e2e-test-plan.md`

### [docseed-750a1584] **Verify Rollback Guard on Fresh `app0`:**
`invariant · kind: semantic · anchors: hardware/esp32s3nano/partitions.csv, sdkconfig.defaults · source_doc: docs/developer/ota-e2e-test-plan.md · evidence: doc:docs/developer/ota-e2e-test-plan.md`

### [docseed-8e182b2f] `GET /api/ble/status` shows BLE `Active` and advertising (optionally confirm advertisement is visible in nRF Connect / LightBlue on a phone or Mac).
`invariant · kind: semantic · anchors: hardware/esp32s3nano/partitions.csv, sdkconfig.defaults · source_doc: docs/developer/ota-e2e-test-plan.md · evidence: doc:docs/developer/ota-e2e-test-plan.md`

### [docseed-eee8c4b4] `hardware/esp32s3nano/partitions.csv` — Waveshare ESP32-S3-Nano (8MB+ flash, QSPI PSRAM)
`invariant · kind: semantic · anchors: hardware/esp32s3nano/partitions.csv · source_doc: docs/design_specification.md · evidence: doc:docs/design_specification.md`
