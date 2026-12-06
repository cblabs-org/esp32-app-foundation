# lib/DeviceCrypto (History)

## Invariants & contracts

### [docseed-02852ad6] If the compiled version is **higher** than the stored version, NVS is updated to the new value.
`invariant · kind: semantic · anchors: lib/DeviceCrypto/DeviceCrypto.hpp, modules/KeyManager/KeyManager.hpp, modules/AuthManager/AuthManager.hpp, include/interfaces/IOTAVerifier.hpp · source_doc: docs/developer/security.md · evidence: doc:docs/developer/security.md`

### [docseed-07a32129] **Why not CA-pinned:** CA certificates expire, and the device may operate for years without firmware updates. A pinned cert that expires would permanently brick OTA capability.
`invariant · kind: semantic · anchors: lib/DeviceCrypto/DeviceCrypto.hpp, modules/KeyManager/KeyManager.hpp, modules/AuthManager/AuthManager.hpp, include/interfaces/IOTAVerifier.hpp · source_doc: docs/developer/security.md · evidence: doc:docs/developer/security.md`

### [docseed-118d1203] **Manifest download** — fetching `manifest.json` for board-specific asset selection.
`invariant · kind: semantic · anchors: lib/DeviceCrypto/DeviceCrypto.hpp, modules/KeyManager/KeyManager.hpp, modules/AuthManager/AuthManager.hpp, include/interfaces/IOTAVerifier.hpp · source_doc: docs/developer/security.md · evidence: doc:docs/developer/security.md`

### [docseed-22a3d609] **Signature field collection** — The `.sig` bytes from the multipart upload are buffered into a 512-byte buffer.
`invariant · kind: semantic · anchors: lib/DeviceCrypto/DeviceCrypto.hpp, modules/KeyManager/KeyManager.hpp, modules/AuthManager/AuthManager.hpp, include/interfaces/IOTAVerifier.hpp · source_doc: docs/developer/security.md · evidence: doc:docs/developer/security.md`

### [docseed-570e77ae] **Why acceptable:** The downloaded firmware is cryptographically signed. `MbedTLSSignatureVerifier` provides payload integrity independent of transport security.
`invariant · kind: semantic · anchors: lib/DeviceCrypto/DeviceCrypto.hpp, modules/KeyManager/KeyManager.hpp, modules/AuthManager/AuthManager.hpp, include/interfaces/IOTAVerifier.hpp · source_doc: docs/developer/security.md · evidence: doc:docs/developer/security.md`

### [docseed-a02bbc51] **Acceptable:** When payload integrity is verified independently. The OTA pipeline uses `setInsecure()` for both manifest and firmware binary downloads because the firmware is cryptographically signed via `MbedTLSSignatureVerifier`. Transport security is redundant with payload verification.
`invariant · kind: semantic · anchors: lib/DeviceCrypto/DeviceCrypto.hpp, modules/KeyManager/KeyManager.hpp, modules/AuthManager/AuthManager.hpp, include/interfaces/IOTAVerifier.hpp · source_doc: docs/developer/security.md · evidence: doc:docs/developer/security.md`

### [docseed-c93a3641] **NOT acceptable:** When transmitting credentials or when the server's identity matters (e.g., `GithubClient` API calls that return release metadata — these use `setCACert()` with the pinned GitHub root CA).
`invariant · kind: semantic · anchors: lib/DeviceCrypto/DeviceCrypto.hpp, modules/KeyManager/KeyManager.hpp, modules/AuthManager/AuthManager.hpp, include/interfaces/IOTAVerifier.hpp · source_doc: docs/developer/security.md · evidence: doc:docs/developer/security.md`

### [docseed-d423742d] If the compiled version is **lower**, the stored value is NOT decreased — the counter is monotonically increasing.
`invariant · kind: semantic · anchors: lib/DeviceCrypto/DeviceCrypto.hpp, modules/KeyManager/KeyManager.hpp, modules/AuthManager/AuthManager.hpp, include/interfaces/IOTAVerifier.hpp · source_doc: docs/developer/security.md · evidence: doc:docs/developer/security.md`
