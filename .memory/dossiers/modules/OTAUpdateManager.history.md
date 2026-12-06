# modules/OTAUpdateManager (History)

## Invariants & contracts

### [docseed-cc15d53a] On boot, `OTAUpdateManager::markAppValid()` calls `checkSecurityVersion()`, which compares the compiled `SECURITY_VERSION` against the value stored in NVS under the `"ota_security"` namespace, key `"sec_ver"`.
`invariant · kind: semantic · anchors: modules/OTAUpdateManager/OTAUpdateManager.hpp · source_doc: docs/developer/security.md · evidence: doc:docs/developer/security.md`

### [docseed-ef30af9d] **OTA Worker Task Uses Internal DRAM**: `OTAUpdateManager` creates its persistent background worker task with `MALLOC_CAP_INTERNAL` (`OTA_TASK_STACK_BYTES = 16384`).
`invariant · kind: semantic · anchors: modules/OTAUpdateManager/OTAUpdateManager.hpp · source_doc: docs/developer/performance-guide.md · evidence: doc:docs/developer/performance-guide.md`

## Ruled out, failure signatures and gotchas

### [docseed-c64682a4] **Strict Synchronous Lifetime:** Payloads passed via the EventBus (`void* payload`) are **only valid for the duration of the synchronous callback execution**. Once `publish()` returns, the memory occupied by the payload may be reclaimed or overwritten (especially if it was allocated on the publisher's stack). If a subscriber needs to use the payload data after the callback returns (e.g. deferri...
`gotcha · kind: semantic · anchors: modules/EventBus/EventBus.hpp, modules/Application/Application.hpp, include/events/AppConfiguringPayload.hpp, modules/OTAUpdateManager/OTAUpdateManager.hpp · source_doc: docs/developer/event-bus.md · evidence: doc:docs/developer/event-bus.md`
