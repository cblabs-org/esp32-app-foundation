# lib/DeviceCrypto

## Invariants & contracts

### [docseed-05be4438] **Grep for `.pem`, `.key`, `.env` in the repo root** → Private keys and secrets must not be committed. Only public keys should be tracked.
`invariant · kind: semantic · anchors: lib/DeviceCrypto/DeviceCrypto.hpp, modules/KeyManager/KeyManager.hpp, modules/AuthManager/AuthManager.hpp, include/interfaces/IOTAVerifier.hpp · source_doc: docs/developer/security.md · evidence: doc:docs/developer/security.md`

### [docseed-1516a4ac] The device operates on a **local WiFi network**, not directly internet-facing.
`invariant · kind: semantic · anchors: lib/DeviceCrypto/DeviceCrypto.hpp, modules/KeyManager/KeyManager.hpp, modules/AuthManager/AuthManager.hpp, include/interfaces/IOTAVerifier.hpp · source_doc: docs/developer/security.md · evidence: doc:docs/developer/security.md`

### [docseed-15b63b1c] **Encryption at Rest**: All secret values are encrypted via `DeviceCrypto` before writing to the filesystem.
`invariant · kind: semantic · anchors: lib/DeviceCrypto/DeviceCrypto.hpp · source_doc: docs/design_specification.md · evidence: doc:docs/design_specification.md`

### [docseed-17e12d97] **Repository access:** Scoped to a **single** repository only.
`invariant · kind: semantic · anchors: lib/DeviceCrypto/DeviceCrypto.hpp, modules/KeyManager/KeyManager.hpp, modules/AuthManager/AuthManager.hpp, include/interfaces/IOTAVerifier.hpp · source_doc: docs/developer/security.md · evidence: doc:docs/developer/security.md`

### [docseed-23103668] The master key is **not exportable** — it exists only in NVS on the physical device.
`invariant · kind: semantic · anchors: lib/DeviceCrypto/DeviceCrypto.hpp · source_doc: docs/developer/security.md · evidence: doc:docs/developer/security.md`

### [docseed-3404aec9] **Concurrent Budget:** At most 2 concurrent TLS connections on a device with ~320KB SRAM.
`invariant · kind: semantic · anchors: lib/DeviceCrypto/DeviceCrypto.hpp, modules/KeyManager/KeyManager.hpp, modules/AuthManager/AuthManager.hpp, include/interfaces/IOTAVerifier.hpp · source_doc: docs/developer/security.md · evidence: doc:docs/developer/security.md`

### [docseed-340fc327] **Check NVS encryption** → Is `CONFIG_NVS_ENCRYPTION` enabled in `sdkconfig`? If not, the DeviceCrypto master key is stored in plaintext flash.
`invariant · kind: semantic · anchors: lib/DeviceCrypto/DeviceCrypto.hpp, modules/KeyManager/KeyManager.hpp, modules/AuthManager/AuthManager.hpp, include/interfaces/IOTAVerifier.hpp · source_doc: docs/developer/security.md · evidence: doc:docs/developer/security.md`

### [docseed-4d8dffa1] The device is **not** a high-value target for state-level adversaries — the security model balances protection against practical attacks with the severe resource constraints of the ESP32.
`invariant · kind: semantic · anchors: lib/DeviceCrypto/DeviceCrypto.hpp, modules/KeyManager/KeyManager.hpp, modules/AuthManager/AuthManager.hpp, include/interfaces/IOTAVerifier.hpp · source_doc: docs/developer/security.md · evidence: doc:docs/developer/security.md`

### [docseed-52c5dd03] **CodeMender finding closure** — `docs/codemender_findings.json:3-15` marked finding `16fcfbbe-e122-5060-9a72-8c32dce3d505` (`CWE-354`, `HIGH`) as `"status": "RESOLVED"` and normalized `"file_path"` to `"lib/DeviceCrypto/DeviceCrypto.cpp"`. **`🟡 MECHANICAL`**
`invariant · kind: semantic · anchors: docs/codemender_findings.json:3-15, lib/DeviceCrypto/DeviceCrypto.cpp · source_doc: docs/release-audits/v1.0.0-beta.1.md · evidence: doc:docs/release-audits/v1.0.0-beta.1.md`

### [docseed-5aeb0afa] **Permissions:** `Contents: Read-only` — no write, no account-level access.
`invariant · kind: semantic · anchors: lib/DeviceCrypto/DeviceCrypto.hpp, modules/KeyManager/KeyManager.hpp, modules/AuthManager/AuthManager.hpp, include/interfaces/IOTAVerifier.hpp · source_doc: docs/developer/security.md · evidence: doc:docs/developer/security.md`

### [docseed-5b36aa02] If compiled `SECURITY_VERSION > stored`, NVS is updated monotonically to the new value.
`invariant · kind: semantic · anchors: lib/DeviceCrypto/DeviceCrypto.hpp, modules/KeyManager/KeyManager.hpp, modules/AuthManager/AuthManager.hpp, include/interfaces/IOTAVerifier.hpp · source_doc: docs/developer/security.md · evidence: doc:docs/developer/security.md`

### [docseed-5f8a5d9b] A binary signed with the **new private key** will be rejected by those devices.
`invariant · kind: semantic · anchors: lib/DeviceCrypto/DeviceCrypto.hpp, modules/KeyManager/KeyManager.hpp, modules/AuthManager/AuthManager.hpp, include/interfaces/IOTAVerifier.hpp · source_doc: docs/developer/security.md · evidence: doc:docs/developer/security.md`

### [docseed-5fa98335] `dossiers/` — one file per area of the code (`hardware/`, `lib/DeviceCrypto/` and so on) with facts, decisions and known pitfalls
`invariant · kind: semantic · anchors: lib/DeviceCrypto, hardware · source_doc: docs/developer/ai-native-development.md · evidence: doc:docs/developer/ai-native-development.md`

### [docseed-60b649fd] `SECURITY_VERSION` is a compile-time macro injected by the build system.
`invariant · kind: semantic · anchors: lib/DeviceCrypto/DeviceCrypto.hpp, modules/KeyManager/KeyManager.hpp, modules/AuthManager/AuthManager.hpp, include/interfaces/IOTAVerifier.hpp · source_doc: docs/developer/security.md · evidence: doc:docs/developer/security.md`

### [docseed-7a4f5a17] **Expiration:** No expiration. Deployed devices may be offline for months; an expired PAT permanently bricks OTA capability.
`invariant · kind: semantic · anchors: lib/DeviceCrypto/DeviceCrypto.hpp, modules/KeyManager/KeyManager.hpp, modules/AuthManager/AuthManager.hpp, include/interfaces/IOTAVerifier.hpp · source_doc: docs/developer/security.md · evidence: doc:docs/developer/security.md`

### [docseed-85cbdfc5] The primary threats are: **unauthorized access** from other devices on the same network, **firmware tampering** via OTA updates, and **credential theft** from flash storage.
`invariant · kind: semantic · anchors: lib/DeviceCrypto/DeviceCrypto.hpp, modules/KeyManager/KeyManager.hpp, modules/AuthManager/AuthManager.hpp, include/interfaces/IOTAVerifier.hpp · source_doc: docs/developer/security.md · evidence: doc:docs/developer/security.md`

### [docseed-935e1688] **TLS Handshake Peak:** ~40–50KB of contiguous heap.
`invariant · kind: semantic · anchors: lib/DeviceCrypto/DeviceCrypto.hpp, modules/KeyManager/KeyManager.hpp, modules/AuthManager/AuthManager.hpp, include/interfaces/IOTAVerifier.hpp · source_doc: docs/developer/security.md · evidence: doc:docs/developer/security.md`

### [docseed-bbeba043] **Security Subsystems:** Initialize `DeviceCrypto.begin()` and `KeyManager.begin(&_deviceCrypto)`.
`invariant · kind: semantic · anchors: lib/DeviceCrypto/DeviceCrypto.hpp, modules/KeyManager/KeyManager.hpp · source_doc: docs/design_specification.md · evidence: doc:docs/design_specification.md`

### [docseed-bc272b4d] **Token type:** Fine-grained Personal Access Token (not classic).
`invariant · kind: semantic · anchors: lib/DeviceCrypto/DeviceCrypto.hpp, modules/KeyManager/KeyManager.hpp, modules/AuthManager/AuthManager.hpp, include/interfaces/IOTAVerifier.hpp · source_doc: docs/developer/security.md · evidence: doc:docs/developer/security.md`

### [docseed-c5db7161] If NVS is erased, all encrypted credentials become **unrecoverable**. This is by design.
`invariant · kind: semantic · anchors: lib/DeviceCrypto/DeviceCrypto.hpp · source_doc: docs/developer/security.md · evidence: doc:docs/developer/security.md`

### [docseed-d0ff2c49] Therefore you must use the **old private key** to sign one final transitional release that ships the **new public key** embedded in firmware — only then can you switch to signing with the new key.
`invariant · kind: semantic · anchors: lib/DeviceCrypto/DeviceCrypto.hpp, modules/KeyManager/KeyManager.hpp, modules/AuthManager/AuthManager.hpp, include/interfaces/IOTAVerifier.hpp · source_doc: docs/developer/security.md · evidence: doc:docs/developer/security.md`

### [docseed-d5773fb4] The master key is a 256-bit AES key generated **once** on first boot via `esp_random()` and persists across firmware updates in NVS.
`invariant · kind: semantic · anchors: lib/DeviceCrypto/DeviceCrypto.hpp · source_doc: docs/developer/security.md · evidence: doc:docs/developer/security.md`

### [docseed-d7ab2fb9] **Acceptable (consumer code only):** When payload integrity is verified independently by a signature check and no credentials travel on the connection.
`invariant · kind: semantic · anchors: lib/DeviceCrypto/DeviceCrypto.hpp, modules/KeyManager/KeyManager.hpp, modules/AuthManager/AuthManager.hpp, include/interfaces/IOTAVerifier.hpp · source_doc: docs/developer/security.md · evidence: doc:docs/developer/security.md`

### [docseed-ebd92b02] **Grep for `setInsecure()`** → For each occurrence, verify the payload has independent integrity verification (e.g., RSA signature). If not, the connection is vulnerable to MITM.
`invariant · kind: semantic · anchors: lib/DeviceCrypto/DeviceCrypto.hpp, modules/KeyManager/KeyManager.hpp, modules/AuthManager/AuthManager.hpp, include/interfaces/IOTAVerifier.hpp · source_doc: docs/developer/security.md · evidence: doc:docs/developer/security.md`

### [docseed-ef46cc5f] Devices in the field verify OTA downloads using the **old public key** embedded in their running firmware.
`invariant · kind: semantic · anchors: lib/DeviceCrypto/DeviceCrypto.hpp, modules/KeyManager/KeyManager.hpp, modules/AuthManager/AuthManager.hpp, include/interfaces/IOTAVerifier.hpp · source_doc: docs/developer/security.md · evidence: doc:docs/developer/security.md`

### [docseed-f15dcc9c] If compiled `SECURITY_VERSION < stored`, `checkSecurityVersion()` logs an `AUDIT_SYNC` rollback event and returns `false` (fail-closed); `markAppValid()` refuses to bless the image and triggers `rollbackFirmware()`.
`invariant · kind: semantic · anchors: lib/DeviceCrypto/DeviceCrypto.hpp, modules/KeyManager/KeyManager.hpp, modules/AuthManager/AuthManager.hpp, include/interfaces/IOTAVerifier.hpp · source_doc: docs/developer/security.md · evidence: doc:docs/developer/security.md`

## Ruled out, failure signatures and gotchas

### [docseed-16abe2da] **Fail-closed PKCS#7 unpadding fix (`CWE-354`)** — `lib/DeviceCrypto/DeviceCrypto.cpp:82-94` changed `removePKCS7Padding()` on padding-byte mismatch from `return paddedLen;` to `return 0;`, ensuring `DeviceCrypto::decrypt()` (`lib/DeviceCrypto/DeviceCrypto.cpp:228-243`) returns `nullptr` (`outLen = 0`) instead of corrupted plaintext. Backed by upgraded RFC 4648 Base64 and 256-bit keyed CBC ho...
`failure-signature · kind: procedural · anchors: lib/DeviceCrypto/DeviceCrypto.cpp:82-94, lib/DeviceCrypto/DeviceCrypto.cpp:228-243, lib/DeviceCrypto/DeviceCrypto.hpp · source_doc: docs/release-audits/v1.0.0-beta.1.md · evidence: doc:docs/release-audits/v1.0.0-beta.1.md`

### [docseed-b3284585] **`DeviceCrypto` & `KeyManager`:** `DeviceCrypto::removePKCS7Padding()` (`DeviceCrypto.cpp:82-94`) now fails closed (`return 0;`) on any padding mismatch (`WO-327.1` CWE-354 fix), verified by `RealDeviceCryptoTest` (`6/6`) and `DeviceCryptoTest` (`8/8`). NVS encryption for the master AES-256 key remains an intentionally documented deferral (`sdkconfig.defaults:161-206`).
`failure-signature · kind: procedural · anchors: sdkconfig.defaults:161-206, lib/DeviceCrypto/DeviceCrypto.hpp, modules/KeyManager/KeyManager.hpp · source_doc: docs/release-audits/v1.0.0-beta.1.md · evidence: doc:docs/release-audits/v1.0.0-beta.1.md`

### [docseed-aca701aa] The `aesKey[32]` array is held in RAM for the lifetime of the process after `begin()` is called.
`gotcha · kind: semantic · anchors: lib/DeviceCrypto/DeviceCrypto.hpp · source_doc: docs/developer/security.md · evidence: doc:docs/developer/security.md`
