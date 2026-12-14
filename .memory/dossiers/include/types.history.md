# include/types (History)

## Invariants & contracts

### [docseed-5b892141] `FrameworkConfig.otaManifestUrl` points to your `manifest-latest` release
`invariant · kind: semantic · anchors: include/types/FrameworkConfig.hpp · source_doc: docs/developer/ota-update-system.md · evidence: doc:docs/developer/ota-update-system.md`

### [docseed-bb385a0a] **Allocate HTTPS client** — `FrameworkSecureClient` on the heap (`std::unique_ptr<FrameworkSecureClient>`) configured with `useDefaultCertBundle()` (ESP-IDF root CA bundle)
`invariant · kind: semantic · anchors: include/types/FrameworkSecureClient.hpp · source_doc: docs/developer/ota-update-system.md · evidence: doc:docs/developer/ota-update-system.md`
