# lib/OTACerts

## Invariants & contracts

### [docseed-9df2db39] **Manifest and signature downloads** (`manifest.json`, `manifest.json.sig`, `.bin.sig`) — `FrameworkSecureClient` with `setCACert(OTA_CA_BUNDLE)`, the root CAs pinned in `lib/OTACerts/OTACerts.h` for `github.com`, `raw.githubusercontent.com` and the GitHub CDN. Redirects are followed manually (at most 5 hops), so each hop is validated.
`invariant · kind: semantic · anchors: lib/OTACerts/OTACerts.h, include/types/FrameworkSecureClient.hpp · source_doc: docs/developer/security.md · evidence: doc:docs/developer/security.md`
