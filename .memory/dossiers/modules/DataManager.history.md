# modules/DataManager (History)

## Invariants & contracts

### [docseed-1874ef91] **All Flash-Writing Task Stacks Must Remain Internal DRAM**: Alongside `httpd`, the `ota_worker` task (`OTA_TASK_STACK_BYTES = 16384`), `DataManager` worker task (`DEFAULT_WORKER_STACK_SIZE = 12288`), `Audit` worker task (`AuditModule`), and `loopTask` (`CONFIG_ESP_MAIN_TASK_STACK_SIZE`) MUST allocate their stacks in internal DRAM (`MALLOC_CAP_INTERNAL`).
`invariant · kind: semantic · anchors: modules/DataManager/DataManager.hpp, include/Audit.h, modules/AuditModule/AuditModule.hpp · source_doc: docs/developer/performance-guide.md · evidence: doc:docs/developer/performance-guide.md`

### [docseed-5350bf8e] `DataManager::setEventBus()` subscribes to `ApplicationEvents::OTA_PREPARING` (and unsubscribes cleanly when replaced or cleared to `nullptr`).
`invariant · kind: semantic · anchors: modules/DataManager/DataManager.hpp · source_doc: docs/developer/ota-update-system.md · evidence: doc:docs/developer/ota-update-system.md`

### [docseed-78197e3d] While `isOtaPaused()` is `true`, `DataManager` skips scheduled `IDataSource::fetchUpdate()` passes (`executeLoop()`) and queued background jobs (`drainJobs()`), and releases its idle `FrameworkSecureClient` (`releaseIdleClients_()`) to free TLS DRAM. When `preparing = false` arrives, `DataManager` clears the pause flag and recreates TLS clients on demand.
`invariant · kind: semantic · anchors: modules/DataManager/DataManager.hpp, include/interfaces/IDataSource.hpp, include/types/FrameworkSecureClient.hpp · source_doc: docs/developer/ota-update-system.md · evidence: doc:docs/developer/ota-update-system.md`

### [docseed-818d9f36] `OTA preparing=1` → BLE pauses (`State::Paused`), `DataManager` pauses and releases buffers.
`invariant · kind: semantic · anchors: modules/DataManager/DataManager.hpp · source_doc: docs/developer/ota-e2e-test-plan.md · evidence: doc:docs/developer/ota-e2e-test-plan.md`

### [docseed-911a321a] `OTA preparing=1` → BLE enters `Paused`, `DataManager` pauses.
`invariant · kind: semantic · anchors: modules/DataManager/DataManager.hpp · source_doc: docs/developer/ota-e2e-test-plan.md · evidence: doc:docs/developer/ota-e2e-test-plan.md`

### [docseed-f6314f33] **Memory preparation** — publish `ApplicationEvents::OTA_PREPARING` (`preparing = true`) so `DataManager` pauses fetches/releases idle TLS buffers and `BLEManager` pauses or tears down BLE (see [§13.3](#133-ota-memory-preparation-events-otapreparing-230))
`invariant · kind: semantic · anchors: modules/DataManager/DataManager.hpp, modules/BLEManager/BLEManager.hpp · source_doc: docs/developer/ota-update-system.md · evidence: doc:docs/developer/ota-update-system.md`
