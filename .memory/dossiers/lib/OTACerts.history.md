# lib/OTACerts (History)

## Invariants & contracts

### [docseed-99ce8d63] Setting `DEFAULT_NONE` while keeping `CONFIG_MBEDTLS_CERTIFICATE_BUNDLE=y` preserves the bundle API — downstream code can still call `esp_crt_bundle_attach()`. It only removes the default CA certificates. If you disable the bundle entirely (`CONFIG_MBEDTLS_CERTIFICATE_BUNDLE=n`), any code calling the bundle API will fail to link.
`invariant · kind: semantic · anchors: lib/OTACerts/OTACerts.h, modules/DataManager/DataManager.hpp, include/types/FrameworkSecureClient.hpp · source_doc: docs/developer/performance-guide.md · evidence: doc:docs/developer/performance-guide.md`
