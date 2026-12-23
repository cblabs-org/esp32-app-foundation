# OTA Update System

> ESP32 App Foundation (c) 2026 CB Labs
>
> The complete OTA update lifecycle — state machine, release channels, signature verification, config snapshots, error codes, and deployment procedures.

---

## 1. Quick-Start Checklist

To enable production OTA in your downstream application:

1. **Generate an RSA key pair** (see [§6. Key Management](#6-key-management)):
   ```bash
   bash scripts/generate_keys.sh
   ```
2. **Configure `FrameworkConfig`** in your `main.cpp`:
   ```cpp
   FrameworkConfig config;
   config.otaManifestUrl = "https://raw.githubusercontent.com/your-org/your-repo/main/manifest.json";
   config.otaPublicKey   = YOUR_PUBLIC_KEY_PEM;  // extern const char[]
   config.otaToken       = nullptr;              // or a PAT/bearer token for private repos
   ```
3. **Set the `SECURITY_VERSION`** in `platformio.ini` `build_flags`:
   ```ini
   build_flags =
       -DSECURITY_VERSION=1
   ```
4. **Tag a release** (or let `deploy_release.py` create/push the tag on `HEAD`):
   ```bash
   git tag v1.0.0
   git push origin v1.0.0
   ```
5. **Sign and deploy** (from your local machine — auto-detects `--boards` and `--security-version` from `platformio.ini`):
   ```bash
   python3 scripts/deploy_release.py --tag v1.0.0 --local --build --private-key keys/private_key.pem
   ```

---

## 2. Architecture Overview

The OTA subsystem follows a layered architecture:

```
┌─────────────────────────────────────────────────┐
│                 Application Hub                  │
│   (BootMode latch, IOtaMaintenanceModule gate,   │
│    Normal-boot markAppValid blessing)            │
└──────────────────┬──────────────────────────────┘
                   │
┌──────────────────▼──────────────────────────────┐
│            OTAUpdateManager (module)             │
│  State machine · FreeRTOS task · REST API ·      │
│  IConfigurable · OtaBootState handoff · EventBus │
└──────┬────────┬────────┬────────┬───────────────┘
       │        │        │        │
┌──────▼──┐ ┌──▼────┐ ┌▼──────┐ ┌▼───────────────┐
│ SemVer  │ │OTAMani│ │Config │ │OTADownloadEngine│
│ (hdr)   │ │fest   │ │Manif. │ │ (lib)           │
│         │ │(lib)  │ │(lib)  │ │                 │
└─────────┘ └───────┘ └───────┘ └──────┬──────────┘
                                       │
                               ┌───────▼──────────┐
                               │ IOTAVerifier      │
                               │ (interface)       │
                               │ MbedTLSSignature  │
                               │ Verifier (impl)   │
                               └──────────────────┘
```

**Key design principle:** The `OTAUpdateManager` module depends on `lib/`
libraries, but the libraries have no knowledge of the module (Hollywood
Principle). The download engine accepts a `WiFiClient&` from the caller —
it never creates its own network client. Every firmware flash runs inside a
dedicated one-shot **OTA Maintenance Boot (`BootMode::OtaMaintenance`)**
coordinated via `lib/OtaBootState/` (see [ADR: Unified Dedicated OTA Maintenance Boot](adr/adr-ota-maintenance-boot.md)).

### Component Responsibilities

| Component | Location | Role |
|-----------|----------|------|
| `OTAUpdateManager` | `modules/OTAUpdateManager/` | Orchestrator — state machine, FreeRTOS task, REST API, EventBus, maintenance boot driver |
| `OtaBootState` | `lib/OtaBootState/` | Pre-`setup()` `RTC_NOINIT_ATTR` one-shot mailbox for `BootMode::OtaMaintenance` & cross-reboot `OtaBootResult` |
| `OTADownloadEngine` | `lib/OTADownloadEngine/` | Binary download, flash write, signature integration |
| `IOTAVerifier` | `include/interfaces/` | Verification interface (three-step: begin/update/verify) |
| `MbedTLSSignatureVerifier` | `lib/OTADownloadEngine/` | RSA+SHA256 verification via mbedtls |
| `SemVer` | `include/types/SemVer.hpp` | Header-only SemVer parsing, formatting, validation, and lexicographical comparison (exported via `AppFoundation.h`) |
| `OTAManifest` | `lib/OTAManifest/` | Multi-channel manifest parser (v2 schema) |
| `ConfigManifest` | `lib/ConfigManifest/` | Three-Tier config lifecycle (Active/Previous/Golden) |

---

## 3. Update Lifecycle

### 3.1 State Machine

```
Idle ──→ Checking ──→ Idle              (no update found)
Idle ──→ Downloading ──→ Verifying ──→ Complete ──→ (reboot)
Any  ──→ Error                          (on failure)
```

| State | Description |
|-------|-------------|
| `Idle` | Ready to accept a check or update |
| `Checking` | Fetching and verifying the signed manifest |
| `Downloading` | FreeRTOS task running the download pipeline |
| `Verifying` | Signature verification in progress |
| `Complete` | Update finalised — waiting for reboot |
| `Error` | An error occurred (query via REST API or `getLastOtaError()`) |

### 3.2 Pipeline Steps (Normal Boot Handoff → Maintenance Boot)

Normal runtime (`BootMode::Normal`) **never** erases or writes OTA flash partitions. Instead, every firmware update executes inside a dedicated one-shot **OTA Maintenance Boot (`BootMode::OtaMaintenance`)** where `bleInUse()` returns `false` pre-`setup()` (releasing ~35–40 KB BT controller DRAM), `BLEManager` / `DataManager` / consumer modules are skipped, and only `IOtaMaintenanceModule` services run:

**Phase A — Normal Boot Manifest Check & Handoff:**
1. `checkForUpdate()` (manual check) or `performUpdate()` on `ota_worker` (`OTA_TASK_STACK_BYTES = 16384`, priority 5) runs **read-only manifest checks** (steps 1–5 below).
2. If an update is confirmed and not vetoed by `_deferralCheck`, `performUpdateTask()` calls `OtaBootState::armPullUpdate(channel, version)` and `esp_restart()` into `BootMode::OtaMaintenance`. (Similarly, `POST /api/ota {"action":"install"}` with a cached `AvailableUpdateInfo` arms `OtaBootState::armPullUpdate()` immediately, replies `HTTP 202 {"status":"rebooting_for_ota"}`, and restarts.)

**Phase B — Maintenance Boot (`BootMode::OtaMaintenance`, `OtaBootIntent::PullUpdate`):**
`OTAUpdateManager::tick()` waits up to **45 s** (`OTA_MAINT_WIFI_TIMEOUT_MS = 45000`) for Wi-Fi STA association, then triggers `performUpdate()` on `ota_worker`:

1. **Guard checks** — firmware updates enabled? `otaManifestUrl` (compiled-in or learned) configured?
2. **Fetch manifest** — allocate `OTAManifest` (`~10.2 KB`) on the heap inside a short-lived scope (`std::unique_ptr<OTAManifest>(new (std::nothrow) OTAManifest{})`) rather than on the 16 KB DRAM task stack, and download `manifest.json` from the learned URL (or fall back to the compiled-in URL; see [§4.1.2](#412-manifest-url-resilience)) using `FrameworkSecureClient` with `setCACert(OTA_CA_BUNDLE)` (falling back to `useDefaultCertBundle()` on TLS cert errors).
3. **Verify manifest signature** (Gate 1) — download `manifest.json.sig`,
   verify the detached RSA-2048 signature. If verification fails on the learned
   URL, fall back to the compiled-in URL. If both fail, abort (fail-closed).
4. **Parse manifest** — extract the channel entry for the device's configured
   channel, check `channel->securityVersion >= getStoredSecurityVersion()`, and select the asset matching `BOARD_ID`. Copy only the resolved asset fields out of the temporary `OTAManifest` scope before freeing it.
5. **Version comparison** — compare the manifest channel version against the
   running firmware version (or allow implicit downgrade when `_channel != _lastCheckedChannel`). If no update, stop here (2 HTTP requests total) and return cleanly to `BootMode::Normal`.
6. **Config snapshot** — `ConfigManifest::snapshotActiveToPrevious()` + `save()` (preserves all on-disk consumer slots from `/config_manifest.json` even though consumer `IConfigurable`s are not loaded in RAM; see [§9. Config Lifecycle](#9-config-lifecycle)).
7. **Init verifier** — load the RSA public key into `MbedTLSSignatureVerifier`.
8. **Allocate HTTPS client** — `FrameworkSecureClient` on the heap (`std::unique_ptr<FrameworkSecureClient>`) configured with `useDefaultCertBundle()` (ESP-IDF root CA bundle).
9. **Create download engine** — configure `OTADownloadEngine` (expected version, expected `size`, expected `sha256`, device User-Agent, progress callback, and rollover-safe 32-bit timeouts via `isTimeoutElapsed()`).
10. **Fetch `.sig`** (Gate 2) — download the firmware signature file from the
    absolute URL in the manifest.
11. **Download and flash** — download firmware from the absolute URL in the
    manifest. Buffer the initial bytes (`>= 288` bytes when expected version is set) to validate the ESP32 magic byte (`0xE9`) and `esp_app_desc_t.version` against `BUILD_VERSION` (injected at build time via CMake `PROJECT_VER`; Gate 3), plus expected `Content-Length` (`OTAError::SizeMismatch`). If any pre-flash check fails, abort before any flash writes occur. Then stream the remaining firmware in 1024-byte chunks, feeding the signature verifier, streaming SHA-256 (`OTAError::Sha256Mismatch`), and the task watchdog.
12. **Finalise and reboot** — persist `_lastCheckedChannel` if changed, wait 2 seconds for EventBus event propagation, execute `_preRebootHook` if set, flush `AUDIT_SYNC`, and call `esp_restart()` into `BootMode::Normal` on the newly flashed partition.

Any error or timeout inside `BootMode::OtaMaintenance` calls `failMaintenanceBoot_()`, which persists an `OtaBootResult` (`Failed`, `WifiTimeout`, or `UploadTimeout`) in `RTC_NOINIT_ATTR`, flushes `AUDIT_SYNC`, and calls `esp_restart()` back to `BootMode::Normal`, where `OTAUpdateManager::begin()` consumes it into `OTAState::Error`, transient `_lastOtaError`, and unacknowledged boot-error fields (`_lastBootErrorMsg`, `_lastBootOutcome`, `_hasUnackedBootError`). `checkOnBoot` and daily automatic checks do **not** clear the unacknowledged boot error — `lastBootError`, `lastBootOutcome`, and the `lastError` fallback remain exposed until cleared by an explicit user action or a successful OTA (Option A).

**Request count summary:**

| Outcome | HTTP Requests |
|---------|---------------|
| No update available | 2 (manifest + manifest signature) |
| Update available | 4 (manifest + manifest sig + firmware + firmware sig) |

### 3.2.1 Two-Step Check → Confirm → Install Flow

For interactive updates (Web Portal and MCP), the framework supports a non-flashing check before entering maintenance boot:

1. **Check (`checkForUpdate()`):** Fetches and verifies `manifest.json` + `manifest.json.sig`, checks anti-rollback `securityVersion`, compares SemVer (plus implicit channel changes), and verifies a `BOARD_ID` asset exists. If an update is available, it populates `AvailableUpdateInfo` (`version`, `channel`, `securityVersion`, `size`, `releaseNotesUrl`) and returns to `OTAState::Idle` without rebooting or flashing.
2. **Inspect:** Callers read `hasUpdateAvailable()` / `getAvailableUpdateInfo()`, `GET /api/ota`, `POST /api/ota` (`{"action": "status"}`), or MCP `ota_get_status` (`update_available`, `available_version`, `available_channel`, `available_security_version`, `available_size`, `available_release_notes_url`).
3. **Confirm Install:** The portal renders `#ota-available-panel` with version, release notes link (when configured), channel, security version, size, and **Confirm Install**, which dispatches `POST /api/ota` (`{"action": "install"}`). In `BootMode::Normal`, this arms `OtaBootState::armPullUpdate()`, returns `HTTP 202 {"status": "rebooting_for_ota"}`, and restarts into `BootMode::OtaMaintenance` to download, verify, and flash. Direct one-step updates (`checkGithub` and `ota_trigger_update`) remain supported via the same maintenance-boot handoff.

### 3.3 Post-Reboot Self-Test

After flashing completes, the device reboots into `BootMode::Normal` on the new firmware in **pending verification** state. `OTAUpdateManager::markAppValid()` is intentionally a no-op during `BootMode::OtaMaintenance` so a stripped-down maintenance boot can never bless an unverified image or `Golden` config manifest. Only in `BootMode::Normal`, after the full `Application` boot sequence (Steps 1–17) and consumer setup succeed, does the application call `otaManager.markAppValid()`. This blessing barrier covers:

- Display hardware bootstrap
- EventBus, LittleFS mount, FrameworkConfig
- DeviceCrypto, KeyManager
- ConfigManager (register + beginAll)
- WiFi, Time, Data, OTA, Web, MCP
- Display integration, carousel board registration
- Registry lock (`_compactAndLock`)

If any step crashes or hangs before `markAppValid()`, the ESP-IDF bootloader
automatically reverts to the previous firmware partition on reboot.

### 3.4 Consumer Scheduling, Deferral Veto & Error Recovery

Downstream applications can customize automatic OTA scheduling and defer automatic updates while critical operations (for example, active BLE transfers or audio/motor cycles) are in progress:

- **Runtime Deferral Veto (`setDeferralCheck`):** Registers a GRAVE-05 raw function pointer + opaque context (`bool (*)(void* ctx)`, no `std::function`):
  ```cpp
  // no-compile: illustrative consumer setup snippet
  otaManager.setDefaultAutoCheck(false);
  otaManager.setDefaultCheckOnBoot(false);
  otaManager.setDeferralCheck([](void* ctx) -> bool {
      auto* appState = static_cast<MyAppState*>(ctx);
      return appState->isBusy(); // true = defer automatic boot/daily OTA
  }, &myAppState);
  ```
  - Consulted in `tick()` before automatic boot and daily scheduled checks, inside `performUpdateTask()` before download/flash on automatic tasks, and on `POST /api/ota {"action": "prepareUpload"}` (returns `HTTP 409` `code: "ota_deferred"` if vetoed).
  - When the callback returns `true`, automatic checks defer cleanly in `OTAState::Idle` without setting `OTAState::Error` or recording a failure.
  - **Manual Bypass:** Explicit pull-OTA user/agent actions (`checkForUpdate()`, `performUpdate()`, `POST /api/ota/check`, `POST /api/ota` `install`/`checkGithub`, `ota_check_now`, `ota_trigger_update`) bypass the deferral callback.
- **Boot-Default Setters (`setDefaultAutoCheck`, `setDefaultCheckOnBoot`):** Set the consumer's factory defaults for `autoCheck` and `checkOnBoot` before `ConfigManager::beginAll()`. Honored by `applyDefaults()`, `resetConfig()`, schema v5→v6 migration, and `applyConfig()` when keys are absent, while explicit persisted JSON keys continue to take precedence.
- **Scheduled-Check Error Recovery:** `tick()` permits automatic boot and daily checks from both `OTAState::Idle` and `OTAState::Error`, clearing transient `_lastOtaError` when a scheduled check fires so a transient network or download failure never permanently wedges future daily checks. Unacknowledged maintenance-boot failures (`lastBootError` / `lastBootOutcome`, with `lastError` falling back to `lastBootError` whenever `_lastOtaError` is null) are intentionally **preserved** across `checkOnBoot` and daily automatic checks until cleared by an explicit user action or a successful OTA.

---

## 4. Release Channels & Manifest-First Discovery

### 4.1 Release Discovery (Manifest-First)

The OTA system uses a **manifest-first** architecture. A single signed
`manifest.json` is the sole entry point for all OTA operations. The manifest
covers all channels, contains absolute download URLs, and is self-describing
(including its own URL for future migration). This eliminates direct GitHub
REST API polling from the OTA path and makes the system fully portable to any
hosting provider.

**Discovery flow:**
```
OTAUpdateManager  → GET manifest.json                 (~3 KB, any host)
                  → GET manifest.json.sig              (~256 bytes)
                  → verify signature → parse → select channel
                  → compare version → stop (if no update)
                  → GET {firmware URL from manifest}    (direct, any host)
                  → GET {firmware.sig URL from manifest} (direct, any host)
                  → verify firmware signature → validate binary header → flash
```

| Channel | Tag Convention | Manifest Behaviour |
|---------|----------------|--------------------|
| `stable` | `v3.1.0` (no suffix) | `channels.stable` entry in manifest |
| `rc` | `v3.2.0-rc.1` | `channels.rc` entry in manifest |
| `beta` | `v3.2.0-beta.1` | `channels.beta` entry in manifest |
| `dev` | `v3.2.0-dev.3` | `channels.dev` entry in manifest |

The deploy script (`scripts/deploy_release.py`) updates the git-managed `manifest.json` in `releases_dir` (auto-detected `./releases/` checkout or current directory `.`, or `--releases-dir`), merges the deployed channel with `size` and `sha256` metadata per board, and runs `apply_risk_floor()` across existing channels (pruning invalid/sub-floor channels, promoting surviving channels when `new_ver > existing_ver`, and normalizing GitHub download URLs). The device simply reads its configured channel from the signed manifest — no scanning, no GitHub API pagination, no floating tags.

### 4.1.1 Manifest Signing

The manifest is signed with the same RSA-2048 key used for firmware binaries:

```
manifest.json         (~3 KB)   — the manifest itself
manifest.json.sig     (256 B)   — detached RSA-2048 / SHA-256 signature
```

**Threat model — why signing is required:**

| Attack | Without signing | With signing |
|---|---|---|
| Point firmware URLs to malicious binary | ✅ Caught by firmware sig | ✅ Caught by manifest sig |
| Redirect `manifestUrl` to attacker server | ❌ **Persistent device capture** | ✅ Caught by manifest sig |
| Suppress updates (version = current) | ❌ Silent denial of service | ✅ Caught by manifest sig |
| Downgrade `securityVersion` | ❌ Weakens anti-rollback | ✅ Caught by manifest sig |

The `manifestUrl` field is a control-plane redirect — an attacker who can
inject a new URL captures the device's OTA channel permanently. Manifest
signing is the gate that prevents this.

**Verification rule:** Verify manifest signature FIRST, then parse. If
verification fails:
1. Do not trust any field from the response
2. If this was the learned URL → fall back to the compiled-in URL
3. If this was the compiled-in URL → abort the check (fail-closed)

### 4.1.2 Manifest URL Resilience

The device maintains **two** manifest URLs:

1. **Compiled-in URL** — set at build time in `FrameworkConfig.otaManifestUrl`,
   never overwritten, survives factory reset
2. **Learned URL** — stored in OTA module config (`learnedManifestUrl` in
   `/mod/ota.json`), updated from the `manifestUrl` field in a **verified**
   manifest response only

**Check order:** Try learned URL first → fall back to compiled-in URL. The
compiled-in URL is an unkillable safety net.

### 4.1.3 Defence-in-Depth

Three independent safety gates, each catching different failure modes:

```
Gate 1: Manifest signature     → prevents tampered URLs, versions, redirects
Gate 2: Firmware signature     → prevents tampered/malicious binaries
Gate 3: Binary version header  → prevents flashing wrong version (esp_app_desc_t check)
```

> **Note:** Gate 3 validates the `esp_app_desc_t.version` field embedded in
> the binary header (buffering at least 288 bytes before beginning flash writes)
> against the expected version (`BinaryVersionMismatch` error code -16). At
> build time, `scripts/inject_version.py` writes `.pio/ota_project_ver.cmake`
> (`set(PROJECT_VER "<version>")`), which `CMakeLists.txt` includes before
> `project.cmake` so ESP-IDF's `esp_app_desc.c` embeds `esp_app_desc_t.version == BUILD_VERSION`.
> Additionally, `OTADownloadEngine` enforces manifest `asset->size` (`SizeMismatch`, -17)
> and streaming SHA-256 (`Sha256Mismatch`, -18) when present.

### 4.2 Historical Context: Why Manifest-First?

Prior versions of the ESP32 App Foundation queried the GitHub REST API (`/repos/{repo}/releases`) directly from the device to discover updates (tracked in Issue #102). This approach was fundamentally flawed for embedded systems:

1. **Payload Size:** The GitHub releases API returns massive JSON payloads (often >100KB) containing verbose metadata for all release assets. The ESP32 cannot reliably buffer or stream-parse this without risking heap exhaustion or `JSON Parse Error: IncompleteInput` crashes.
2. **Rate Limiting:** Unauthenticated API calls from devices sharing a NAT IP were quickly rate-limited by GitHub (60 requests/hour), breaking update checks entirely.
3. **Pagination Complexity:** Finding the latest beta release often required paginating through multiple API responses on the device.

PR-36 removed on-device GitHub REST API querying and replaced it with the **manifest-first** architecture. Off-device, `scripts/deploy_release.py` builds a compact (~3 KB) multi-channel `manifest.json`, signs it with RSA-2048 (`manifest.json.sig`), and commits/pushes both files to the git-managed manifest repository (or `./releases/` checkout). The ESP32 only ever downloads this tiny, static, signed file via a direct CDN/raw URL (no API rate limits), completely eliminating large JSON parse crashes and heap pressure on the device.

### 4.3 Channel Configuration

The active channel is persisted as an `IConfigurable` field in `/mod/ota.json` (allowlist: `"stable"`, `"beta"`, `"rc"`, `"dev"`):

```json
{
  "schema": 6,
  "channel": "stable",
  "autoCheck": true,
  "checkOnBoot": true,
  "updatesEnabled": true,
  "checkHour": 3,
  "lastCheckedChannel": "stable",
  "learnedManifestUrl": ""
}
```

**Change channel via REST API:**
```bash
curl -X POST http://<device-ip>/api/ota \
  -H "Content-Type: application/json" \
  -d '{"action": "setChannel", "channel": "beta"}'
```
Invalid channel names (anything outside `{"stable", "beta", "rc", "dev"}`) are rejected with HTTP `400`.

**Change channel via web portal:** Use the OTA tab → Channel dropdown (`Stable`, `Beta`, `RC`, `Dev`).

> [!WARNING]
> **Current release-channel gap (`#365`):** `OTAUpdateManager` defaults to `"stable"` (retained pending a maintainer policy decision), while published releases in the releases repository currently provide `dev`/`beta` channels (and no `esp32dev` asset yet). Fresh devices on default configuration log:
>
> ```text
> Channel '%s' not found in manifest (channels=%d) — no update for this channel
> ```
>
> (for example, `Channel 'stable' not found in manifest (channels=...) — no update for this channel`; see `modules/OTAUpdateManager/OTAUpdateManager.cpp:789,1111`). This is fail-closed and non-fatal; devices remain idle until switched via `POST /api/ota {"action": "setChannel", "channel": "dev"}` (or `"beta"`) or the Web Portal OTA tab, or until a `stable` release with an `esp32dev` asset is published.

### 4.4 Implicit Downgrade

When the channel changes (e.g., `beta` → `stable` or `rc` → `stable`), `performUpdateTask()` detects
that `_channel != _lastCheckedChannel` and allows an implicit version change even if the
remote version is numerically lower than the running firmware. `_lastCheckedChannel` is persisted
only after a confirmed up-to-date check or after a downgrade/upgrade download and verification
succeeds (never before a downgrade download completes, preventing a failed attempt from stranding
the device on the old version).

### 4.5 SemVer Comparison

`include/types/SemVer.hpp` (exported via `AppFoundation.h`) provides header-only, zero-allocation, fail-closed version parsing and lexicographical comparison using wide `uint32_t` components (no bit-packing):

```cpp
FirmwareVersion running{};
FirmwareVersion remote{};

if (parseVersionTag("v3.1.0", running) &&
    parseVersionTag("v3.2.0-beta.1", remote) &&
    remote > running) {
    // Update available
}
```

**Channel ordering:** `DEV(0) < BETA(1) < RC(2) < STABLE(3)` — a stable
release always sorts higher than any pre-release of the same major.minor.patch.
Canonical cross-language rules live in `include/types/semver_spec.json` and are
shared with Python release/build tooling via `scripts/semver_tags.py`.

---

## 5. Signature Verification

The framework uses RSA-2048 streaming signature verification via the `IOTAVerifier` interface. When `FrameworkConfig.otaPublicKey` is configured, the pipeline is **fail-closed** — unsigned or mis-signed firmware is always rejected. When the public key is `nullptr`, verification is skipped (development only).

> For detailed coverage of signature verification, anti-rollback, key rotation,
> and the DRAM task constraint, see [Security § OTA Firmware Security](security.md#8-ota-firmware-security).

---

## 6. Key Management

### 6.1 Generate Keys

```bash
# Generate a new RSA key pair (2048-bit)
bash scripts/generate_keys.sh
```

This creates:
- `keys/private_key.pem` — **keep secret, never commit to git**
- `keys/public_key.pem` — embed in your firmware via a `const char[]`

### 6.2 Embed the Public Key

In your downstream app, create a header with the PEM-encoded public key:

```cpp
// ota_public_key.h
#pragma once

const char OTA_PUBLIC_KEY[] = R"(
-----BEGIN PUBLIC KEY-----
MIIBIjANBgkqhkiG9w0BAQEFAAOCAQ8AMIIBCgKCAQEA...
-----END PUBLIC KEY-----
)";
```

Then reference it in your `FrameworkConfig`:

```cpp
#include "ota_public_key.h"

FrameworkConfig config;
config.otaPublicKey = OTA_PUBLIC_KEY;
```

### 6.3 Key Rotation

Key rotation requires a two-step transitional release: ship a firmware signed with the **old** key that embeds the **new** public key, then switch to signing with the new key.

> For the full step-by-step rotation procedure and security warnings, see [Security § Key Rotation](security.md#key-rotation).

---

## 7. Private Repository & PAT Configuration

If your OTA releases are hosted in a **private** GitHub repository, devices need a
Personal Access Token (PAT) to authenticate manifest and asset downloads. This
section covers token creation, repository layout options, and the
`deploy_release.py --repo` flag.

### 7.1 PAT Creation Walkthrough

1. Go to **GitHub → Settings → Developer settings → Personal access tokens → Fine-grained tokens**
2. Click **Generate new token**
3. Set **Token name** (e.g., `ota_update_token`)
4. Set **Expiration** to **No expiration**
5. Under **Repository access**, select **Only select repositories** → choose your OTA repo
6. Under **Repository permissions**, set **Contents** to **Read-only**
7. Leave all other permissions at **No access**
8. Click **Generate token** and copy the token immediately

> **Warning:** Treat the PAT like a private key. Never commit it to git. Store it
> in a separate `otaSecrets.hpp` header that is listed in `.gitignore`.

### 7.2 Repository Configuration

| Setup | `config.otaManifestUrl` | `otaSecrets.hpp` | `deploy_release.py` |
|---|---|---|---|
| Single private repo | `"https://raw.githubusercontent.com/owner/repo/main/manifest.json"` | Include PAT via `config.otaToken` | (default) |
| Split releases repo | `"https://raw.githubusercontent.com/owner/releases-repo/main/manifest.json"` | Include PAT via `config.otaToken` | `--repo owner/releases-repo --releases-dir ./releases` |
| Public repo | `"https://raw.githubusercontent.com/owner/public-repo/main/manifest.json"` | Omit (`nullptr`) | (default) |

**Split releases repo** is recommended for blast-radius reduction: your source
code repo and your firmware releases repo are separate. Devices only need
read access to the releases repo.

### 7.3 Deploy Script `--repo` Usage

When using a split releases repo, pass `--repo` to `deploy_release.py` so the
GitHub Release is created in the correct repository:

```bash
python scripts/deploy_release.py --tag v1.0.0 --private-key private_key.pem --local --repo owner/releases-repo
```

The `--repo` flag is passed through to `gh release create` and `gh release upload`.
If omitted, the script defaults to the current repository's `origin` remote.

---

## 8. Multi-Architecture Support

### 8.1 Manifest Schema (v2)

The manifest uses a multi-channel schema with absolute asset URLs. A single
manifest covers all channels and all boards:

```json
{
  "manifestVersion": 1,
  "manifestUrl": "https://raw.githubusercontent.com/owner/repo/main/manifest.json",
  "channels": {
    "stable": {
      "version": "v1.0.0",
      "securityVersion": 1,
      "assets": [
        {
          "board": "esp32dev",
          "firmwareUrl": "https://github.com/.../releases/download/v1.0.0/firmware-esp32dev.bin",
          "signatureUrl": "https://github.com/.../releases/download/v1.0.0/firmware-esp32dev.bin.sig",
          "size": 1341651,
          "sha256": "abc123..."
        }
      ]
    },
    "dev": {
      "version": "v1.1.0-dev.3",
      "securityVersion": 1,
      "assets": [
        {
          "board": "esp32dev",
          "firmwareUrl": "https://github.com/.../releases/download/v1.1.0-dev.3/firmware-esp32dev.bin",
          "signatureUrl": "https://github.com/.../releases/download/v1.1.0-dev.3/firmware-esp32dev.bin.sig",
          "size": 1345000,
          "sha256": "def456..."
        }
      ]
    }
  }
}
```

**Key properties:**
- `manifestVersion: 1` — integer schema version, consistent with `IConfigurable::getSchemaVersion()` convention
- `manifestUrl` — self-referencing URL; device stores this for future migration (see [§4.1.2](#412-manifest-url-resilience))
- `channels` — keyed by channel name, each containing version + per-board assets
- Asset URLs are **absolute** — no GitHub URL construction needed on-device

### 8.2 Board ID Injection

Each PlatformIO environment defines a `BOARD_ID` macro:

```ini
[esp32dev_common]
build_flags =
    ${env:base_esp32.build_flags}
    -DBOARD_HEADER=\"hardware/esp32dev/board.h\"
    # ...shared flags...

[env:esp32dev]
build_flags =
    ${esp32dev_common.build_flags}
    -DBOARD_ID=\"esp32dev\"

[env:esp32dev_ota]
extends = env:esp32dev
build_flags =
    ${esp32dev_common.build_flags}
    -DBOARD_ID=\"esp32dev_ota\"
    -D WITH_OTA
lib_deps =
    ${env:esp32dev.lib_deps}
    OTAUpdateManager

[env:esp32s3nano]
build_flags =
    ${esp32s3nano_common.build_flags}
    -DBOARD_ID=\"esp32s3nano\"
```

> [!NOTE]
> **`scripts/deploy_release.py` parity:** `[env:esp32dev_ota]` uses `[esp32dev_common]` + `-DBOARD_ID=\"esp32dev_ota\"` (mirroring `[env:esp32s3nano_ble_ota]`), passing `validate_board_ids(["esp32dev_ota"], dry_run=False)`. `test_repo_platformio_board_ids_match_env_names` enforces parity across environments.

The orchestrator calls `findAssetForBoard(channelEntry, BOARD_ID)` to resolve
the correct firmware binary for the running board from the manifest's channel
assets.

---

## 9. Config Lifecycle

### 9.1 Three-Tier Model

The `ConfigManifest` library manages configuration versioning across OTA updates:

| Tier | Description | Snapshot Trigger |
|------|-------------|-----------------|
| **Active** | Currently running config schema version per module | Updated by `ConfigManager` during `beginAll()` |
| **Previous** | Config state before the last OTA download | `snapshotActiveToPrevious()` — called before OTA download |
| **Golden** | Last-known-good config (firmware blessed) | `snapshotActiveToGolden()` — called from `markAppValid()` |

### 9.2 OTA Integration Points

```
  OTA Download Triggered
         │
         ▼
  snapshotActiveToPrevious() + save()
         │
         ▼
  Download → Flash → Reboot
         │
         ▼
  Boot Sequence (Steps 1-17)
         │
         ▼
  Step 17b: markAppValid()
         │
         ▼
  snapshotActiveToGolden() + save()
```

### 9.3 Config Persistence

Config manifest is persisted at `/config_manifest.json` on LittleFS. Per-module
configs are at `/mod/<namespace>.json`.

---

## 10. Anti-Rollback & Predecessor-Verified Rollback

The framework enforces a software-based anti-rollback counter using the `SECURITY_VERSION` compile-time macro and an NVS monotonic counter (`"ota_security"` / `"sec_ver"`):

1. **Pre-flash manifest check:** Before downloading firmware, `performUpdateTask()` compares `channel->securityVersion` against `getStoredSecurityVersion()` and aborts if `channel->securityVersion < stored`.
2. **Post-boot blessing check:** On boot, `markAppValid()` calls `checkSecurityVersion()`, which fails closed (`false`) if compiled `SECURITY_VERSION < stored`, refuses to bless the image, and triggers forced recovery via `rollbackFirmware(true)` (`securityBypass = true`).

> **Hardware vs. Software `secure_version`:** `CONFIG_BOOTLOADER_APP_ANTI_ROLLBACK` is **not enabled** in `sdkconfig.defaults`, so hardware `esp_app_desc_t.secure_version` is `0` on current builds. Software anti-rollback tracks `-DSECURITY_VERSION=N` in `"ota_security"` / `"sec_ver"`, and the predecessor snapshot records the running build's `SECURITY_VERSION` in `"ota_rollback"` / `"sec_ver"`.

### Predecessor-Verified Manual Rollback (`"ota_rollback"` NVS)

Manual rollback uses a dedicated NVS namespace (`"ota_rollback"`, separate from `"ota_security"`). Immediately before committing a new image — across all three commit paths: pull-OTA (`OTADownloadEngine::setPreCommitCallback()`), signed upload (`finaliseSignedUpload()`), and direct upload (`endUpdate()`) — `recordPredecessorSnapshot()` persists the currently running partition's `"sha256"`, `"proj"` (`project_name`), `"ver"`, `"sec_ver"` (`SECURITY_VERSION`), and `"valid"=1` (written last so a partial write never marks an incomplete record valid).

`canRollback()` and `selectRollbackPartition()` enforce **5 eligibility checks** via `evaluateRollbackEligibility()`:
1. **Valid target image:** Inactive OTA partition exists, has a valid `esp_app_desc_t` magic word, starts with `0xE9` (`ESP_IMAGE_HEADER_MAGIC`), and passes `esp_image_verify(ESP_IMAGE_VERIFY_SILENT, ...)`.
2. **Predecessor record exists:** `"ota_rollback"` has `"valid" == 1` and a 32-byte `"sha256"`.
3. **Project match:** Target `esp_app_desc_t.project_name` matches the running app and recorded `"proj"` (when non-empty).
4. **Non-regressing security version:** When `targetSecureVersion > 0`, requires `targetSecureVersion >= getStoredSecurityVersion()`. When `targetSecureVersion == 0` (the default with `CONFIG_BOOTLOADER_APP_ANTI_ROLLBACK` unset) and `storedSecurityVersion > 0`, requires recorded `"ota_rollback"/"sec_ver" >= getStoredSecurityVersion()`.
5. **SHA-256 match:** Target partition SHA-256 (`esp_partition_get_sha256()`) matches recorded `"ota_rollback"/"sha256"`.

- **Forced `markAppValid()` Bypass:** If `checkSecurityVersion()` fails during post-boot blessing, `markAppValid()` calls `rollbackFirmware(true)` (`securityBypass = true`), bypassing checks 2–5 so the unblessed firmware can still recover to the inactive slot (check 1 still applies).
- **Clear on Manual Rollback:** After a manual rollback succeeds (`esp_ota_set_boot_partition()` returns `ESP_OK`), the `"ota_rollback"` namespace is cleared so subsequent rollback calls return HTTP `409` instead of ping-ponging back to the reverted image.
- **Abort Scrub Hygiene:** When an upload fails, is rejected, or hits the 30 s chunk-stall timeout, `abortAndScrubInactiveSlot_()` calls `Update.abort()` and erases sector 0 (first 4 KB) of the inactive OTA slot.

Increment `SECURITY_VERSION` in `platformio.ini` `build_flags` when a release contains a security fix that must not be rolled back past.

> **Warning:** Incrementing `SECURITY_VERSION` is a **one-way operation**. Once
> devices update past this barrier, manual rollback cannot revert to any firmware
> with a lower security version — even via the web portal rollback button.

> For the full anti-rollback implementation details and check logic, see [Security § Anti-Rollback Protection](security.md#anti-rollback-protection).

---

## 11. CI/CD Pipeline

### 11.1 Stage 1: GitHub Actions (CI)

The [`.github/workflows/ci.yml`](../../.github/workflows/ci.yml) workflow runs lint/secret scans, Playwright web tests, native unit tests + doc C++ sample compilation, and the `firmware-build` matrix across `esp32dev`, `esp32dev_ha`, `esp32dev_ota`, `esp32s3nano`, `esp32s3nano_ble`, `crowpanel-128-rotary`, `sample-app`, and `template-app` (plus a Path B standalone submodule smoke test). After building each matrix entry, CI runs `scripts/check_firmware_size.py --project-dir <dir> --env <env> --warn-pct 85 --fail-pct 98 --github-annotations` to report app-slot utilization.

You can either build locally (`deploy_release.py --local --build`) or download unsigned build artifacts from a CI workflow run (`deploy_release.py --run-id <run-id>`).

### 11.2 Stage 2: Local Release (`scripts/deploy_release.py`)

Run `scripts/deploy_release.py` on your local machine (macOS or Linux):

```bash
# Local clean build + sign + publish (auto-detects tag, boards, and SECURITY_VERSION):
python3 scripts/deploy_release.py --local --build --private-key private_key.pem

# Explicit tag, boards, security version, and split releases checkout:
python3 scripts/deploy_release.py \
    --tag v1.0.0 \
    --local --build \
    --boards esp32dev,esp32s3nano \
    --security-version 1 \
    --repo owner/releases-repo \
    --releases-dir ./releases \
    --private-key private_key.pem
```

**CLI Flags & Consumer Auto-Detection:**
- **`--tag`** (optional): Release tag (e.g., `v1.0.0`). When omitted, `resolve_tag()` runs `git tag --points-at HEAD` and deterministically selects the highest SemVer tag (handles multi-tag `HEAD` cleanly without `git describe` ambiguity).
- **`--private-key`** (required): Path to the local RSA-2048 private key PEM.
- **`--local [--build]`** vs **`--run-id <id>`** (mutually exclusive): Use local `.pio/build/<board>/firmware.bin` artifacts (with optional clean `pio run -t clean && pio run` via `--build`) or download unsigned CI artifacts via `gh run download`.
- **`--boards`** (optional): Comma-separated board environments. When omitted, auto-detects `[platformio] default_envs` from `platformio.ini`, falling back to `esp32dev,esp32s3nano`.
- **`--security-version`** (optional): Anti-rollback counter (`>= 0`) propagated into the manifest channel's `securityVersion`. When omitted, auto-extracts `-DSECURITY_VERSION=N` from `platformio.ini` (maximum across sections, falling back to `0`).
- **`--repo`** / **`--releases-dir`** / **`--sign-only`** / **`--dry-run`**: Target GitHub repository slug, local git checkout for `manifest.json` (auto-detects `./releases/` if `.git` exists, else `.`), local sign+hash only without publishing, or dry-run preview.

**Pipeline Execution Order:**
1. **Gate 1 — Clean working tree (`preflight_gates(..., check_clean=True, check_tag=False)`):** Runs *first*, before mutating any git tags, so ESP-IDF's `git describe --dirty` never appends `-dirty` to `esp_app_desc_t.version`.
2. **Prerequisites check (`check_prerequisites`):** Verifies `gh`, `openssl`, the private key file, and `pio` (when `--build` is set).
3. **Tag synchronization (`ensure_tag_on_head`):** Creates or moves `--tag` onto `HEAD` and pushes it to `origin` before building so `scripts/inject_version.py` bakes the exact tag into `BUILD_VERSION` and `.pio/ota_project_ver.cmake` (`PROJECT_VER`).
4. **Gate 2 — Tag on `HEAD` (`preflight_gates(..., check_clean=False, check_tag=True)`):** Verifies `git tag --points-at HEAD` contains `--tag` (deterministic across multi-tag `HEAD` commits).
5. **Build / collect or download:** Runs clean per-board PlatformIO builds (`pio run -e <board> -t clean` then `pio run -e <board>`) when `--build` is used so CMake does not cache a stale `PROJECT_VER`, then stages `release/firmware-<board>.bin` (or downloads CI artifacts).
6. **Sign & hash:** Signs each board binary (`openssl dgst -sha256 -sign <key>`) and generates `firmware-<board>.bin.sha256` using Python's built-in `hashlib.sha256` (`generate_manifest.sha256_file()`, cross-platform on macOS and Linux with no external `sha256sum` dependency).
7. **GitHub Release (`create_release`):** Creates the versioned GitHub Release (`gh release create`, passing `--prerelease` automatically for `dev`/`beta`/`rc` tags) and uploads `*.bin`, `*.bin.sig`, and `*.bin.sha256`.
8. **Git-managed manifest (`update_manifest`):** Pulls `origin/main` in `releases_dir`, reads existing `manifest.json`, calls `generate_manifest.build_channel_entry()` to emit the channel entry with `securityVersion` and per-board `size` (bytes) + `sha256` hex digest on every asset, runs `apply_risk_floor()` (pruning invalid/sub-floor channels, promoting surviving channels when `new_ver > existing_ver`, and normalizing GitHub asset URLs), sets `manifestUrl` to `https://raw.githubusercontent.com/<repo>/main/manifest.json`, signs `manifest.json` → `manifest.json.sig`, commits, and pushes to `origin/main`.

### 11.3 Why Sign Locally?

The private key must **never** be stored in GitHub Secrets or any remote system.
The CI pipeline or local build produces unsigned binaries; the human operator signs them and the manifest with the locally-held private key before publishing the release.

---

## 12. REST API & MCP Tool Reference

| Method | Route | Body | Description |
|--------|-------|------|-------------|
| `GET` | `/api/ota` | — | Readiness & maintenance status: `{ "status": "ready" }`, `update_available`, `available_*` metadata, `otaMaintenanceMode` (`bool`), `otaBootIntent` (`"none"` / `"pull"` / `"upload"`), `uploadWindowRemainingSec`, `lastBootError` and `lastBootOutcome` (`"none"` / `"failed"` / `"wifi_timeout"` / `"upload_timeout"`, present while an unacked maintenance-boot failure is active), `lastError` (transient `_lastOtaError`, falling back to `lastBootError` when active; all three error fields omitted when inactive), and `release_notes_url` (when configured) |
| `POST` | `/api/ota/check` | — | Non-flashing manifest check; returns `update_available`, `available_version`, `channel`, `security_version`, `size`, `release_notes_url` (HTTP 409 if busy, HTTP 500 on fetch/verify error) |
| `POST` | `/api/ota` | `{ "action": "check" }` | Alias for `POST /api/ota/check` |
| `POST` | `/api/ota` | `{ "action": "install" }` | Arms `PullUpdate` maintenance boot (`202 {"status":"rebooting_for_ota"}` when cached, or checks manifest first) and restarts into `BootMode::OtaMaintenance` |
| `POST` | `/api/ota` | `{ "action": "checkGithub" }` | Legacy/one-step check + maintenance-boot handoff if an update is available |
| `POST` | `/api/ota` | `{ "action": "prepareUpload" }` | Checks `_deferralCheck`, arms `UploadWindow` (carrying active `AuthManager` session token if any), returns `202 {"status":"rebooting_for_upload","timeoutSec":120}` + restarts (or `200 {"status":"ready","otaMaintenanceMode":true}` if already in `UploadWindow`) |
| `POST` | `/api/ota` | `{ "action": "status" }` | Returns state, version, channel, boardId, autoCheck, checkOnBoot, updatesEnabled, checkHour, dram/stack info, progress, `update_available` + `available_*`, `otaMaintenanceMode`, `otaBootIntent`, `uploadWindowRemainingSec`, `release_notes_url`, `lastBootError` and `lastBootOutcome` (`"none"` / `"failed"` / `"wifi_timeout"` / `"upload_timeout"`, while unacked), and `lastError` (falling back to `lastBootError` when no transient `_lastOtaError` is set; all three omitted when inactive) |
| `POST` | `/api/ota` | `{ "action": "setChannel", "channel": "<ch>" }` | Change update channel (`stable`, `beta`, `rc`, `dev`; HTTP 400 otherwise) |
| `POST` | `/api/ota` | `{ "action": "rollback", "confirm": "ROLLBACK" }` | Synchronously validates the `"ota_rollback"` predecessor snapshot and updates the boot partition (`409` on eligibility failure, `500` on `esp_ota_set_boot_partition()` error, `200 {"status":"ok"}` only after update succeeds); clears `"ota_rollback"`, runs `AUDIT_SYNC` + `_preRebootHook`, delays 500 ms, and reboots |
| `POST` | `/api/ota` | `{ "action": "markValid" }` | Bless the running firmware (no-op in `BootMode::OtaMaintenance`) |
| `POST` | `/api/ota/upload` | Multipart (`firmware-*.bin.sig` before `firmware-*.bin`) | Stream-upload and verify a signed firmware image (requires `BootMode::OtaMaintenance`; returns `HTTP 409` `code: "ota_boot_required"` in `BootMode::Normal`) |

### Manual Signed Upload (`POST /api/ota/upload`)

- **Normal-Boot Upload Gate (`HTTP 409`):** `BootMode::Normal` never erases or writes flash partitions. In `BootMode::Normal`, `OTAUpdateManager::registerRoutes()` registers a lightweight pre-body `PsychicHandler` on `POST /api/ota/upload` that replies **HTTP `409 Conflict`** with `Connection: close` and returns `ESP_FAIL` (closing the keep-alive socket) without reading the multipart request body (`handleSignedUpload()` also returns `ESP_FAIL` directly on `!isOtaMaintenance()`):
  ```json
  {"status":"error","code":"ota_boot_required","msg":"Call POST /api/ota {\"action\":\"prepareUpload\"} first"}
  ```
- **Web Portal Automation (`ota.js`):** Clicking **Upload Firmware** executes the 3-step flow automatically while keeping the selected `.bin` and `.sig` `File` objects in browser memory:
  1. `POST /api/ota {"action":"prepareUpload"}` (preserves active browser session token across reboot via `OtaBootState`).
  2. Poll `GET /api/ota` every 1000 ms (up to 30 s) until `otaMaintenanceMode === true`.
  3. Stream multipart `POST /api/ota/upload` via `XMLHttpRequest` inside the 120 s `UploadWindow`.
- **Dynamic upload limit (`IWebContributor`):** `OTAUpdateManager` overrides `getApiPrefix()` (`"/api/ota"`, capped at `getMaxPostBody()` = `4096` bytes for JSON control calls) and `getUploadPath()` (`"/api/ota/upload"`). `WebServerManager` exempts `getUploadPath()` from the small JSON cap and enforces `getMaxUploadSize()` (`0` = server dynamic partition-aware limit `min(ESP.getFreeSketchSpace() + 4096, 4 MiB)`, fallback `2 MiB`), preventing spurious HTTP `413` rejections on firmware binaries larger than 2 MiB.
- **Upload lifecycle & fail-closed checks (in `BootMode::OtaMaintenance`):**
  1. Rejects non-streaming concurrent OTA activity (for example, submitting an upload while a pull-OTA or `checkOnBoot` is in `Checking` / `Downloading`) with HTTP `409` (`_uploadConflict`). Because `httpd` runs a single worker task (`#359` Option A; no second worker added on no-PSRAM boards), concurrent requests arriving **during an active streaming multipart upload** may queue or time out while the worker executes `onUpload` → `Update.write()`.
  2. Requires `FrameworkConfig::otaPublicKey != nullptr` unless `OTA_ALLOW_UNSIGNED` is defined at build time (HTTP `400` fail-closed).
  3. Requires the `.sig` part (256-byte RSA-2048) to arrive **before** `.bin`. At `.bin` `index == 0` (when `otaPublicKey != nullptr`), a missing or wrong-length `.sig` (`!= 256` bytes) is rejected with HTTP `400` (`"Signature file required"` or `"Invalid signature length (expected 256 bytes)"`) **before** `Update.begin()` (zero flash erase/write).
  4. Validates the ESP32 `0xE9` magic byte on the first firmware chunk (HTTP `400` on mismatch), calls `Update.begin(UPDATE_SIZE_UNKNOWN)`, and streams chunks simultaneously into `MbedTLSSignatureVerifier::update()` and `Update.write()` while publishing `ota.progress` every `>= 64 KB` and resetting the `120 s` idle window (`OTA_MAINT_UPLOAD_WINDOW_MS`) and `30 s` chunk-stall timer.
  5. After all multipart parts arrive, `finaliseSignedUpload()` retains a defense-in-depth non-empty `.sig` check (HTTP `400` if missing when keyed) and runs `MbedTLSSignatureVerifier::verify()`. Invalid signatures call `abortAndScrubInactiveSlot_()` (`Update.abort()` + erase sector 0 / first 4 KB of the inactive slot) and return HTTP `403`. Valid signatures call `ConfigManifest::snapshotActiveToPrevious()` + `save()` **only once** right before `Update.end(true)` (never prematurely in `handleSignedUpload()`, avoiding LittleFS wear on failed uploads), `recordPredecessorSnapshot()`, `Update.end(true)`, clear any unacknowledged boot error, emit `OTA_PROGRESS` (`complete = true`, `success = true`), return HTTP `200`, and reboot into `BootMode::Normal`.
  6. **Failure / Timeout Recovery:** Any upload rejection, flash write error, 30 s mid-upload stall (calling `abortAndScrubInactiveSlot_()`), or 120 s idle window expiry calls `failMaintenanceBoot_()`, persisting `OtaBootResult` (`Failed` or `UploadTimeout`) and `AUDIT_SYNC` before rebooting back to `BootMode::Normal`, where `OTAUpdateManager::begin()` exposes the error in `lastBootError`, `lastBootOutcome`, and `lastError` (falling back to `lastBootError` across `checkOnBoot` and daily auto-checks until cleared by an explicit user action or successful OTA).

### MCP Tools (`IMCPContributor`)

- **`ota_get_status`** (read-only): Returns `state`, `version`, `channel`, `last_check_ms`, `auto_check`, `check_on_boot`, `updates_enabled`, `update_available`, `available_*` fields when available, and `last_error`.
- **`ota_check_now`** (mutating): Runs `checkForUpdate()` synchronously without flashing and returns `update_available`, `latest_version`, `channel`, `security_version`, `size`, and `release_notes_url`.
- **`ota_trigger_update`** (mutating): Clears transient `Error` state and starts the full `performUpdate()` download/flash pipeline.

### Examples

**Check for updates (two-step non-flashing):**
```bash
curl -X POST http://<device-ip>/api/ota/check
```

**Confirm and install available update:**
```bash
curl -X POST http://<device-ip>/api/ota \
  -H "Content-Type: application/json" \
  -d '{"action": "install"}'
```

**Query status:**
```bash
curl -X POST http://<device-ip>/api/ota \
  -H "Content-Type: application/json" \
  -d '{"action": "status"}'
```

**Rollback (requires confirmation):**
```bash
curl -X POST http://<device-ip>/api/ota \
  -H "Content-Type: application/json" \
  -d '{"action": "rollback", "confirm": "ROLLBACK"}'
```

> **Note:** The `rollback` action requires `"confirm": "ROLLBACK"` in the POST
> body; without this exact string, the server responds with HTTP `403`. The handler
> runs `selectRollbackPartition()` synchronously **before** sending a response:
> HTTP `409` on eligibility failure (see [§10. Anti-Rollback & Predecessor-Verified Rollback](#10-anti-rollback--predecessor-verified-rollback)),
> HTTP `500` on `esp_ota_set_boot_partition()` failure, and HTTP `200 {"status":"ok"}`
> only after the boot partition switch succeeds and `"ota_rollback"` is cleared.
> `AUDIT_SYNC`, `_preRebootHook`, a 500 ms delay, and `esp_restart()` follow the `200` response.

---

## 13. EventBus Integration

### 13.1 Progress Events

Subscribe to `"ota.progress"` for real-time update status:

```cpp
app.getEventBus().subscribe("ota.progress", [](const void* payload) {
    auto* event = static_cast<const OTAProgressEvent*>(payload);
    Serial.printf("OTA: %.0f%% — %s\n", event->progress * 100, event->status);
    if (event->complete) {
        Serial.printf("OTA %s\n", event->success ? "succeeded" : "failed");
    }
});
```

### 13.2 Event Payload

```cpp
struct OTAProgressEvent {
    float progress;       // 0.0 to 1.0
    const char* status;   // Human-readable status
    bool complete;        // True when OTA cycle is finished
    bool success;         // True if succeeded (valid only when complete)
};
```

Events are published:
- At each major pipeline step (checking, downloading, verifying, complete, error)
- From a fixed publisher-side ring buffer (`_progressRing`, 8 slots for non-terminal events, plus a separate 2-slot `_terminalProgressRing` reserved exclusively for `complete == true` events so rapid progress bursts can never overwrite a queued terminal payload before asynchronous `esp_event` delivery)
- With non-terminal progress throttling: non-terminal `ota.progress` events publish when progress changes by **≥ 2%** (`0.02f`) **or** **≥ 250 ms** have elapsed since the previous publish; initial `0%` events, status string transitions, and terminal `complete == true` events always publish immediately without throttling
- With `complete=true` on both success and failure

> **Subscriber Lifetime Note:** Payloads passed into `EventCallback` are only valid for the duration of the callback invocation. Subscribers that defer work to `tick()` or another task must copy the fields before returning (see [Event Bus §2](event-bus.md#2-payload-lifetime-rule)).

### 13.3 Dedicated OTA Maintenance Boot & Cross-Reboot Observability (`#341`)

Runtime `ApplicationEvents::OTA_PREPARING` and `BLEOtaMode::Pause` / `FullTeardown` were removed and replaced by **Dedicated OTA Maintenance Boot (`BootMode::OtaMaintenance`)**:

- **Pre-`setup()` one-shot mailbox (`OtaBootState`):** `OtaBootState::latchEarly()` validates `esp_reset_reason() == ESP_RST_SW`, magic words, schema version, and IEEE CRC-32, copies `OtaBootRequest` into BSS RAM, and immediately zeroes `RTC_NOINIT_ATTR` so any crash, brownout, or watchdog reset automatically returns to `BootMode::Normal`.
- **Early BT DRAM release (`bleInUse()`):** In `modules/BLEManager/BLEStack.cpp`, `extern "C" bool bleInUse(void)` returns `!OtaBootState::latchEarly().isOtaMaintenance()`, causing `initArduino()` to free ~35–40 KB of BT controller DRAM before `setup()` begins. `BLEManager::begin()` stays `State::Disabled` and `DataManager::begin()` skips creating its background worker task or TLS client.
- **Minimal service allowlist (`IOtaMaintenanceModule`):** `Application::registerModule<T>()` admits only `IOtaMaintenanceModule` services (plus `IBootReporter` / `IStatusReporter`), while display modules continue receiving `ota.progress` events to render update progress.
- **Cross-reboot error reporting (`OtaBootResult`):** Any maintenance-boot failure (`Failed`), 45 s Wi-Fi STA timeout (`WifiTimeout`), or 120 s upload window expiry (`UploadTimeout`) persists `OtaBootResult` in `RTC_NOINIT_ATTR` and reboots into `BootMode::Normal`. `OTAUpdateManager::begin()` calls `OtaBootState::consumeResult()`, transitions to `OTAState::Error`, and exposes `lastBootError`, `lastBootOutcome`, and `lastError` (falling back to `lastBootError` whenever no transient `_lastOtaError` is set) in `GET /api/ota`, `POST /api/ota {"action":"status"}`, and the Web Portal. Under Option A, this boot-failure record survives `checkOnBoot` and daily automatic checks until cleared by an explicit user action or successful OTA.

---

## 14. Safety Mechanisms

### 14.1 Auto-Rollback (Bootloader)

**Prerequisite:** `CONFIG_BOOTLOADER_APP_ROLLBACK_ENABLE=y` in
`sdkconfig.defaults`.

If the new firmware crashes or hangs during boot before `markAppValid()` is
called, the ESP-IDF bootloader automatically reverts to the previous partition.

### 14.2 Task Watchdog (TWDT)

The OTA FreeRTOS task subscribes to the Task Watchdog Timer:

```cpp
esp_task_wdt_add(NULL);   // Subscribe at task start
// ... download loop ...
esp_task_wdt_delete(NULL); // Unsubscribe before exit
```

With `CONFIG_ESP_TASK_WDT_PANIC=y`, a TWDT timeout triggers:
**Hung download → Watchdog timeout → Kernel panic → Reboot → Auto-rollback**

No human intervention required.

### 14.3 Closed Safety Loop

The combination of auto-rollback and task watchdog creates a closed safety loop:

```
Bad firmware flashed
        │
        ▼
  Device reboots
        │
        ├── Boot crash before markAppValid()
        │           │
        │           ▼
        │   Bootloader auto-rollback
        │
        └── Download hangs (network issue)
                    │
                    ▼
            TWDT timeout → panic → reboot → auto-rollback
```

---

## 15. FrameworkConfig Reference

`FrameworkConfig` carries only the compile-time secrets the framework cannot
know. The master update kill-switch is now a persisted OTA module setting
(`updatesEnabled`, below); `otaQuietHour` was removed — it was never implemented,
and daily scheduling is handled by `checkHour`.

| Field | Type | Default | Description |
|-------|------|---------|-------------|
| `otaPublicKey` | `const char*` | `nullptr` | PEM-encoded RSA public key (for manifest + firmware sig verification) |
| `otaManifestUrl` | `const char*` | `nullptr` | Compiled-in manifest URL — unkillable fallback for manifest-first OTA |
| `otaToken` | `const char*` | `nullptr` | Optional bearer token for authenticated manifest/asset downloads |
| `otaReleaseNotesUrl` | `const char*` | `nullptr` | Optional release notes URL template (e.g. `"https://github.com/org/repo/releases/tag/{version}"`), exposed as `release_notes_url` in `/api/ota` and `/api/system` |

### IConfigurable Fields (persisted in `/mod/ota.json`, schema version 6)

| Field | Type | Default | Description |
|-------|------|---------|-------------|
| `channel` | `char[16]` | `"stable"` | Active release channel (`stable`, `beta`, `rc`, `dev`) |
| `autoCheck` | `bool` | `true` | Enable scheduled/boot auto-checks |
| `checkOnBoot` | `bool` | `true` | Trigger an auto-check when Wi-Fi connects on boot |
| `updatesEnabled` | `bool` | `true` | Master kill-switch for applying firmware updates |
| `checkHour` | `uint8_t` | `3` | Hour (0–23) for the daily scheduled check |
| `lastCheckedChannel` | `char[16]` | `""` | Implicit downgrade detection (persisted only after confirmed check or verified flash) |
| `learnedManifestUrl` | `char[256]` | `""` | Learned manifest URL — updated from verified manifest responses |

---

## 16. Troubleshooting

### Common Issues

| Symptom | Cause | Resolution |
|---------|-------|------------|
| "Missing .sig file — update rejected" | Release is missing signature file | Run `deploy_release.py` to sign and re-upload |
| `OTAError::SignatureFetchFailed` | `.sig` file download failed (404 or network) | Verify the `.sig` asset exists in the GitHub release |
| `OTAError::SignatureVerifyFailed` | Binary was modified or wrong key used | Re-sign with the correct private key |
| `OTAError::InsufficientSpace` | Binary too large for OTA partition | Reduce firmware size or increase partition size |
| `OTAError::BinaryHeaderInvalid` | Downloaded file is not ESP32 firmware | Check release assets — ensure `.bin` is a valid firmware |
| `OTAError::TooManyRedirects` | GitHub CDN redirect loop | Retry; check network connectivity |
| Device rolls back after update | New firmware crashes before `markAppValid()` | Debug the crash; check serial logs from the new firmware |
| Channel change doesn't trigger update | `lastCheckedChannel` already matches | Check `/mod/ota.json` on the device filesystem |

### Error Code Reference

| Code | Value | Description |
|------|-------|-------------|
| `None` | 0 | Success |
| `HttpConnectionFailed` | -1 | TCP/TLS connection failed |
| `HttpWrongResponseCode` | -2 | Unexpected HTTP status |
| `HttpFileNotFound` | -3 | 404 — asset not found |
| `HttpForbidden` | -4 | 403 — access denied |
| `ServerNoContentLength` | -5 | Missing Content-Length header |
| `TooManyRedirects` | -6 | Exceeded 5 redirect hops |
| `InsufficientSpace` | -7 | Binary exceeds free sketch space |
| `NoOtaPartition` | -8 | No OTA partition in partition table |
| `BinaryHeaderInvalid` | -9 | First byte is not `0xE9` |
| `SignatureFetchFailed` | -10 | Failed to download `.sig` |
| `SignatureVerifyFailed` | -11 | Cryptographic verification failed |
| `UpdateBeginFailed` | -12 | `Update.begin()` returned false |
| `UpdateWriteFailed` | -13 | Incomplete chunk write |
| `UpdateEndFailed` | -14 | `Update.end()` returned false |
| `StreamReadTimeout` | -15 | Download stream timed out |
| `BinaryVersionMismatch` | -16 | Binary's embedded version doesn't match expected |
| `SizeMismatch` | -17 | Downloaded firmware size does not match expected |
| `Sha256Mismatch` | -18 | Firmware SHA-256 checksum does not match expected |

---

## 17. Security Checklist

Before deploying to production, verify the OTA security posture:

- [ ] `FrameworkConfig.otaPublicKey` is set to your PEM-encoded RSA public key
- [ ] `FrameworkConfig.otaManifestUrl` points to your git-managed raw `manifest.json` URL (or compiled-in fallback URL)
- [ ] `SECURITY_VERSION` is set in all PlatformIO environments
- [ ] `manifest.json` is signed and pushed on every deploy
- [ ] `manifest.json.sig` (detached signature) accompanies the manifest
- [ ] All `.bin` assets have corresponding `.bin.sig` files
- [ ] The `deploy_release.py` script is used for signing (not CI)
- [ ] All three defence-in-depth gates are active (manifest sig → firmware sig → binary version header)

> For the full security audit checklist (private key handling, bootloader rollback,
> TWDT panic, NVS encryption), see [Security § Security Audit Checklist](security.md#10-security-audit-checklist).
>
> For on-device bench and production validation procedures, see [OTA End-to-End Test Plan](ota-e2e-test-plan.md).
