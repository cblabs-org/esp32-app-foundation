# include (History)

## Invariants & contracts

### [docseed-2587c836] Structural configurations ([FrameworkConfig.hpp](../../include/FrameworkConfig.hpp))
`invariant · kind: semantic · anchors: include/AppFoundation.h · source_doc: docs/developer/architecture-overview.md · evidence: doc:docs/developer/architecture-overview.md`

## Ruled out, failure signatures and gotchas

### [docseed-804ab9c7] **Download and flash** — download firmware from the absolute URL in the manifest. Buffer the initial bytes (`>= 288` bytes when expected version is set) to validate the ESP32 magic byte (`0xE9`) and `esp_app_desc_t.version` against `BUILD_VERSION` (injected at build time via CMake `PROJECT_VER`; Gate 3), plus expected `Content-Length` (`OTAError::SizeMismatch`). If any pre-flash check fails,...
`failure-signature · kind: procedural · anchors: include/BUILD_VERSION.h · source_doc: docs/developer/ota-update-system.md · evidence: doc:docs/developer/ota-update-system.md`
