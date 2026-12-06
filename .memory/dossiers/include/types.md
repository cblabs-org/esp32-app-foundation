# include/types

## Invariants & contracts

### [docseed-2a52701b] Requires `FrameworkConfig::otaPublicKey != nullptr` unless `OTA_ALLOW_UNSIGNED` is defined at build time (HTTP `400` fail-closed).
`invariant · kind: semantic · anchors: include/types/FrameworkConfig.hpp · source_doc: docs/developer/ota-update-system.md · evidence: doc:docs/developer/ota-update-system.md`

### [docseed-3679cbec] **Configure `FrameworkConfig`** in your `main.cpp`:
`invariant · kind: semantic · anchors: include/types/FrameworkConfig.hpp · source_doc: docs/developer/ota-update-system.md · evidence: doc:docs/developer/ota-update-system.md`

### [docseed-5ccf58ec] `FrameworkConfig.otaManifestUrl` points to your git-managed raw `manifest.json` URL (or compiled-in fallback URL)
`invariant · kind: semantic · anchors: include/types/FrameworkConfig.hpp · source_doc: docs/developer/ota-update-system.md · evidence: doc:docs/developer/ota-update-system.md`

### [docseed-693cf001] `FrameworkConfig.otaPublicKey` is set to your PEM-encoded RSA public key
`invariant · kind: semantic · anchors: include/types/FrameworkConfig.hpp · source_doc: docs/developer/ota-update-system.md · evidence: doc:docs/developer/ota-update-system.md`

### [docseed-7e1370b8] **Fail-Closed Security Invariant**: When an RSA public key is configured in `FrameworkConfig.otaPublicKey`:
`invariant · kind: semantic · anchors: include/types/FrameworkConfig.hpp · source_doc: docs/design_specification.md · evidence: doc:docs/design_specification.md`

### [docseed-88fb0603] **Firmware binary download** — `FrameworkSecureClient::useDefaultCertBundle()`, the ESP-IDF root CA bundle.
`invariant · kind: semantic · anchors: include/types/FrameworkSecureClient.hpp · source_doc: docs/developer/security.md · evidence: doc:docs/developer/security.md`

### [docseed-8b6bddee] **`ctx.client`**: Pre-configured `WiFiClient*` using the ESP-IDF certificate bundle (`FrameworkSecureClient`) when `requiresTls() == true` (default), or standard `WiFiClient` when `false`. Consumers do NOT construct their own TLS clients or call `setInsecure()`.
`contract · kind: semantic · anchors: include/types/FrameworkSecureClient.hpp · source_doc: .agents/skills/framework-expert/SKILL.md · evidence: doc:.agents/skills/framework-expert/SKILL.md`

### [docseed-957363b0] `types/` — Framework value types (FetchContext, AppState, etc.)
`invariant · kind: semantic · anchors: include/types · source_doc: .agents/skills/framework-expert/SKILL.md · evidence: doc:.agents/skills/framework-expert/SKILL.md`

### [docseed-9eb9efb5] Structural configurations ([FrameworkConfig.hpp](../../include/types/FrameworkConfig.hpp))
`invariant · kind: semantic · anchors: include/types/FrameworkConfig.hpp · source_doc: docs/developer/architecture-overview.md · evidence: doc:docs/developer/architecture-overview.md`

### [docseed-aa9e7884] **Load FrameworkConfig:** Store internal `FrameworkConfig` and configure publishing throttles.
`invariant · kind: semantic · anchors: include/types/FrameworkConfig.hpp · source_doc: docs/design_specification.md · evidence: doc:docs/design_specification.md`

### [docseed-b72d9513] **Verifier initialisation** — On the first firmware chunk, a `MbedTLSSignatureVerifier` is heap-allocated and initialized with the public key from `FrameworkConfig`.
`invariant · kind: semantic · anchors: include/types/FrameworkConfig.hpp · source_doc: docs/developer/security.md · evidence: doc:docs/developer/security.md`

### [docseed-bb385a0a] **Allocate HTTPS client** — `FrameworkSecureClient` on the heap (`std::unique_ptr<FrameworkSecureClient>`) configured with `useDefaultCertBundle()` (ESP-IDF root CA bundle)
`invariant · kind: semantic · anchors: include/types/FrameworkSecureClient.hpp · source_doc: docs/developer/ota-update-system.md · evidence: doc:docs/developer/ota-update-system.md`

### [docseed-c6c5e82a] Validating user credentials (defined via `FrameworkConfig` or stored in a secure partition)
`invariant · kind: semantic · anchors: include/types/FrameworkConfig.hpp · source_doc: docs/developer/extending-the-web-portal.md · evidence: doc:docs/developer/extending-the-web-portal.md`

### [docseed-d1ff705a] **Compiled-in URL** — set at build time in `FrameworkConfig.otaManifestUrl`, never overwritten, survives factory reset
`invariant · kind: semantic · anchors: include/types/FrameworkConfig.hpp · source_doc: docs/developer/ota-update-system.md · evidence: doc:docs/developer/ota-update-system.md`

### [docseed-ebff34e2] **Fail-closed key check** — Unless `OTA_ALLOW_UNSIGNED` is explicitly defined at build time, uploads are rejected with HTTP `400` when `FrameworkConfig::otaPublicKey == nullptr`. Similarly, the `ota_signature` precondition reports `Cause::NotConfigured` (`met = false`) when `otaPublicKey == nullptr` (or `Cause::FallbackEngaged` when `OTA_ALLOW_UNSIGNED` is defined), and `Cause::Met` (`met = t...
`invariant · kind: semantic · anchors: include/types/FrameworkConfig.hpp · source_doc: docs/developer/security.md · evidence: doc:docs/developer/security.md`
