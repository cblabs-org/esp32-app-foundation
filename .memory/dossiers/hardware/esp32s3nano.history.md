# hardware/esp32s3nano (History)

## Invariants & contracts

### [docseed-32489ca0] `POST /api/ota {"action":"status"}` reports `state: "idle"`, `boardId: "esp32s3nano_ble_ota"`, `dram_free_bytes`, and `dram_max_alloc_bytes`.
`invariant · kind: semantic · anchors: hardware/esp32s3nano/partitions.csv, sdkconfig.defaults · source_doc: docs/developer/ota-e2e-test-plan.md · evidence: doc:docs/developer/ota-e2e-test-plan.md`

### [docseed-8b60e67e] **Pass Criteria:** Returns **HTTP `409`** (no valid inactive `app1` partition yet).
`invariant · kind: semantic · anchors: hardware/esp32s3nano/partitions.csv, sdkconfig.defaults · source_doc: docs/developer/ota-e2e-test-plan.md · evidence: doc:docs/developer/ota-e2e-test-plan.md`
