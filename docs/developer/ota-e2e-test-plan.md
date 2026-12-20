# OTA End-to-End Test Plan

> ESP32 App Foundation (c) 2026 CB Labs
>
> Step-by-step on-device E2E verification runbook covering Dedicated OTA Maintenance Boot (`BootMode::OtaMaintenance`), Normal-boot `HTTP 409` upload gating, signed uploads via `prepareUpload`, live HTTPS pull-OTA, failure/timeout `OtaBootResult` recovery, verified rollback, and multi-channel switching.

This plan verifies every part of the OTA lifecycle that USB-flashed unit and hardware tests cannot cover: live TLS downloads, `prepareUpload` → `UploadWindow` → multipart signed uploads over HTTP, real flash writes into `app1` and back to `app0`, bootloader partition switching, Normal-boot-only `markAppValid()`, verified rollback, `BootMode::OtaMaintenance` DRAM headroom (`bleInUse() == false`) and `OtaBootResult` error recovery, and multi-channel switching.

---

## 1. Execution Tracks

| Track | When to Run | What It Covers | External Dependencies |
| :--- | :--- | :--- | :--- |
| **Track 1 — Offline LAN Bench E2E** | Before merging OTA PRs | Phases 0, 1, 2, 6A, 6C (Normal-boot `409` gate, `prepareUpload` → `UploadWindow` → `app0` ↔ `app1`, bad-sig/timeout `OtaBootResult` recovery, HTTP 409 concurrency, verified rollback, audit log) | Local Wi-Fi + signing key matching [`include/publicKey.hpp`](../../include/publicKey.hpp) (or temporary local keypair via [`scripts/generate_keys.sh`](../../scripts/generate_keys.sh), never committed) |
| **Track 2 — Full Production Pull-OTA E2E** | After merging OTA PRs to `main` | **All Phases (0–6)** — closes `#103` and `#104` | Interactive passphrase run of [`scripts/deploy_release.py`](../../scripts/deploy_release.py) pushing to `cblabs-org/esp32-app-foundation-releases` (or a staging release repo) |
| **Track 3 — First Consumer E2E (Echenon)** | After Track 2 passes | Phases 3–4 on `ex3-waveshare-nano` (`WITH_OTA` + `WITH_BLE` + LVGL + `setDeferralCheck` active-ride guard) | Echenon release repo + real consumer binary footprint |

---

## 2. Pre-Flight Requirements & Invariants

1. **`BOARD_ID` Parity & Length Enforced (`esp32s3nano_ble_ota`):**
   - `[env:esp32s3nano_ble_ota]` in [`platformio.ini`](../../platformio.ini) compiles with `-DBOARD_ID="esp32s3nano_ble_ota"` (19 chars, within `OTAManifest`'s `kMaxBoardIdLen = 24` / 23-char payload limit), matching `--boards esp32s3nano_ble_ota` in `deploy_release.py`.
   - `deploy_release.py` mechanically runs `validate_board_ids()` in pre-flight to abort if any target board exceeds 23 characters or if its PlatformIO `-DBOARD_ID` differs from the manifest `"board"` key.
2. **No Self-Signed Local HTTPS for Pull-OTA:**
   - `downloadRawFile_()` in [`modules/OTAUpdateManager/OTAUpdateManager.cpp`](../../modules/OTAUpdateManager/OTAUpdateManager.cpp) strictly validates TLS against `OTA_CA_BUNDLE` → `esp_crt_bundle` (`useDefaultCertBundle()`), with **no `setInsecure()` fallback**.
   - Pull-OTA endpoints **must** present a publicly trusted certificate (GitHub Releases / `raw.githubusercontent.com`, or a Cloudflare Tunnel / Let's Encrypt reverse proxy).
3. **Clean Builds Between Versions (Gate 3):**
   - Always run a clean rebuild between version tags (handled automatically by `deploy_release.py --build`) so [`scripts/inject_version.py`](../../scripts/inject_version.py) regenerates `.pio/ota_project_ver.cmake` and `esp_app_desc_t.version` matches `BUILD_VERSION`.
4. **Local Tag Hygiene (Track 2):**
   - Ensure no stale local bench tags (such as unpushed test tags) linger on feature commits; real release tags (`v1.0.0-beta.X`) must sit on merged `main` commits.
5. **Auth Header Note:**
   - On a fresh unconfigured `AuthManager`, `/api/*` endpoints work directly. If a portal password is set, authenticate via `/api/auth/login` and pass `-H "Authorization: Bearer $TOKEN"` on every `curl` call below.
6. **Monotonic `SECURITY_VERSION` in NVS:**
   - `-DSECURITY_VERSION=1` ([`platformio.ini`](../../platformio.ini)) is persisted monotonically in NVS. Do **not** flash a `SECURITY_VERSION=2` test build onto a dev bench unit unless you plan to erase NVS afterwards.
7. **Passphrase Caching (`--passphrase-env` / `key-manager`):**
   - Pass `--passphrase-env OTA_SIGN_PASS` to `deploy_release.py` so OpenSSL receives `-passin env:OTA_SIGN_PASS` without leaving secrets on disk or CLI arguments. Either run via `key-manager` (`ota-signing-passphrase` → `OTA_SIGN_PASS`) or export `OTA_SIGN_PASS` once in a local shell session.

---

## 3. Phase 0 — Bench Setup & Baseline (`app0`, Version A)

**Target hardware:** Waveshare ESP32-S3-Nano (`16 MB` flash, `8 MB` OPI PSRAM, dual `4 MiB` OTA slots `app0`/`app1` per [`hardware/esp32s3nano/partitions.csv`](../../hardware/esp32s3nano/partitions.csv), `CONFIG_BOOTLOADER_APP_ROLLBACK_ENABLE=y` in [`sdkconfig.defaults`](../../sdkconfig.defaults)).

1. **USB-flash Version A** (built from the initial release tag) into `app0` and start a **continuous serial monitor** at `115200` baud (keep logging across every reboot for the entire session).
2. **Provision Wi-Fi STA** via the SoftAP captive portal so the device boots into `AppState::Running`, and record its LAN IP (`export DEVICE_IP=<ip>`).
3. **Verify Baseline State:**
   ```bash
   curl -s http://$DEVICE_IP/api/system | jq '{firmware_version, ota_running_partition, heap_free, heap_max_alloc, psram_free}'
   curl -s -X POST http://$DEVICE_IP/api/ota -H 'Content-Type: application/json' -d '{"action":"status"}' | jq .
   curl -s http://$DEVICE_IP/api/ble/status | jq .
   ```
   - **Pass Criteria:**
     - `ota_running_partition == "app0"` and `firmware_version == "<Version A>"`.
     - `POST /api/ota {"action":"status"}` reports `state: "idle"`, `boardId: "esp32s3nano_ble_ota"`, `otaMaintenanceMode: false`, `otaBootIntent: "none"`, `dram_free_bytes`, and `dram_max_alloc_bytes`.
     - `GET /api/ble/status` shows BLE `Active` and advertising (optionally confirm advertisement is visible in nRF Connect / LightBlue on a phone or Mac).
4. **Verify Rollback Guard on Fresh `app0`:**
   ```bash
   curl -i -X POST http://$DEVICE_IP/api/ota -H 'Content-Type: application/json' -d '{"action":"rollback","confirm":"ROLLBACK"}'
   ```
   - **Pass Criteria:** Returns **HTTP `409`** (manual rollback requires a verified `"ota_rollback"` NVS predecessor snapshot — `sha256`, `project_name`, security version, and `esp_image_verify` + `0xE9` header magic — so even a stale or incompatible image left in `app1` after a USB reflash is rejected with `409`).

---

## 4. Phase 1 — Manual Signed Upload E2E (`app0` → `app1`, `prepareUpload` → `BootMode::OtaMaintenance`)

Validates the Normal-boot `HTTP 409` upload gate (`ota_boot_required`), `POST /api/ota {"action":"prepareUpload"}` session-preserving reboot into `UploadWindow`, `/api/ota/upload` body-size exemption ([`modules/WebServer/WebServer.cpp`](../../modules/WebServer/WebServer.cpp)), fail-closed RSA-2048 verification, `OtaBootResult` return to `BootMode::Normal` on rejection/timeout, `ConfigManifest` snapshot, `AUDIT_SYNC`, and real partition boot into `app1`.

**Prep:** Build a clean **Version B** binary (`firmware-B.bin` with a distinct `BUILD_VERSION`), sign it (`firmware-B.bin.sig` via RSA-2048 SHA-256 PKCS#1 v1.5 matching the compiled-in public key), and generate a dummy invalid signature (`head -c 256 /dev/zero > bad.sig`).

> [!NOTE]
> `handleSignedUpload()` in [`modules/OTAUpdateManager/OTAUpdateManager.cpp`](../../modules/OTAUpdateManager/OTAUpdateManager.cpp) identifies multipart fields by `.bin` and `.sig` extension from `Content-Disposition`. The `signature` part (`.sig`, 256-byte RSA-2048) **MUST** be sent **before** the `firmware` part (`.bin`), matching `ota.js`. At `.bin` `index == 0` (when `otaPublicKey != nullptr`, respecting `OTA_ALLOW_UNSIGNED` when `otaPublicKey == nullptr`), `handleSignedUpload()` validates `.sig` presence and exact 256-byte RSA-2048 length before calling `Update.begin()`.

### 1A — Normal-Boot Upload Gate (`HTTP 409`)
While running in `BootMode::Normal` (without calling `prepareUpload`):
```bash
curl -i -F "signature=@firmware-B.bin.sig" -F "firmware=@firmware-B.bin" http://$DEVICE_IP/api/ota/upload
```
- **Pass Criteria:**
  - Returns **HTTP `409 Conflict`** with JSON `code: "ota_boot_required"` and `Connection: close`.
  - In `BootMode::Normal`, `POST /api/ota/upload` is rejected immediately before reading the multipart body by a pre-body `PsychicHandler`, returning `ESP_FAIL` to close the keep-alive socket (and `handleSignedUpload()` also returns `ESP_FAIL` directly).
  - Serial confirms `Update.begin()` was **never** called and `app0` remains untouched.

### 1B — Enter `UploadWindow` & Negative Checks (Missing / Corrupted Signature)
Enter `BootMode::OtaMaintenance` via `prepareUpload`, poll `GET /api/ota` until `otaMaintenanceMode == true`, and verify fail-closed rejection:
```bash
curl -i -X POST http://$DEVICE_IP/api/ota -H 'Content-Type: application/json' -d '{"action":"prepareUpload"}'
# Poll until otaMaintenanceMode == true (typically 2–4 s):
curl -s http://$DEVICE_IP/api/ota | jq '{otaMaintenanceMode, otaBootIntent, uploadWindowRemainingSec}'

# Test 1: Missing signature
curl -i -F "firmware=@firmware-B.bin" http://$DEVICE_IP/api/ota/upload
```
- **Pass Criteria (Missing Signature):**
  - `prepareUpload` returns **HTTP `202`** (`{"status":"rebooting_for_upload","timeoutSec":120}`).
  - In maintenance boot, `GET /api/ble/status` (or serial log) confirms BLE is `Disabled` (`bleInUse() == false`).
  - `/api/ota/upload` without `.sig` (or with a wrong-length `.sig`, `!= 256` bytes for RSA-2048) is rejected at `.bin` `index == 0` **before** `Update.begin()` (zero flash erase/write — `Update.abort()` is not needed for a rejected pre-`begin()` upload), returns **HTTP `400`** (NOT `413`) with body containing `"Signature file required"` or `"Invalid signature length (expected 256 bytes)"`, writes `OtaBootResult`, and reboots back to `BootMode::Normal`.
  - After reconnect in `BootMode::Normal`, `GET /api/ota` reports `otaMaintenanceMode: false`, `lastBootOutcome: "failed"`, `lastBootError: "Signature file required"`, and `lastError: "Signature file required"` (falling back to `lastBootError` whenever no transient `_lastOtaError` is set), and `GET /api/ble/status` confirms BLE returned to `Active` / advertising. All three error fields survive `checkOnBoot` and daily automatic checks until cleared by an explicit user action or successful OTA (Option A).

Repeat `prepareUpload` → poll `GET /api/ota`, then upload with `bad.sig`:
```bash
curl -i -X POST http://$DEVICE_IP/api/ota -H 'Content-Type: application/json' -d '{"action":"prepareUpload"}'
# Poll GET /api/ota until otaMaintenanceMode == true
curl -i -F "signature=@bad.sig" -F "firmware=@firmware-B.bin" http://$DEVICE_IP/api/ota/upload
```
- **Pass Criteria (Corrupted Signature):**
  - Streams the entire firmware binary without HTTP `413`, then returns **HTTP `403`** (`"Signature verification failed — firmware rejected"`).
  - Device writes `OtaBootResult`, flushes `AUDIT_SYNC`, and reboots back to `BootMode::Normal` on `app0` (`Version A`).
  - `POST /api/ota {"action":"status"}` reports `state: "error"`, `lastBootOutcome: "failed"`, `lastBootError`, and `lastError` (preserved across `checkOnBoot` and daily auto-checks until cleared by an explicit user action or successful OTA); BLE returns to `Active` / advertising.

### 1C — Positive: `prepareUpload` → Valid Signed Upload (`app0` → `app1`) & Web Portal Flow
Re-enter `UploadWindow` via `prepareUpload`, poll `GET /api/ota`, and upload the validly signed image (also test the 1-click **Upload Firmware** button in the Web Portal OTA tab, where `ota.js` preserves your portal login session across the reboot automatically):
```bash
curl -i -X POST http://$DEVICE_IP/api/ota -H 'Content-Type: application/json' -d '{"action":"prepareUpload"}'
# Poll GET /api/ota until otaMaintenanceMode == true
curl -i -F "signature=@firmware-B.bin.sig" -F "firmware=@firmware-B.bin" http://$DEVICE_IP/api/ota/upload
```
- **Pass Criteria:**
  - Returns **HTTP `200`** (`"Firmware verified and flashed — rebooting"`).
  - Serial log sequence shows:
    1. `OTA Maintenance Boot active (intent=upload)` with BLE `Disabled` and `DataManager` skipped.
    2. Periodic `Upload: <N> KB written to flash` + throttled `ota.progress` events with zero EventBus drops or heap exhaustion.
    3. `Upload: RSA-2048 verification PASSED` → `ConfigManifest::snapshotActiveToPrevious()` (all consumer config slots preserved) → `Update.end(true)` → `AUDIT_SYNC` → reboot to `BootMode::Normal`.
  - After reconnect (~5–10 s):
    - `GET /api/system` reports **`ota_running_partition == "app1"`** and **`firmware_version == "<Version B>"`**.
    - Serial confirms `markAppValid()` succeeded in `BootMode::Normal` (app blessed).
    - `GET /api/ble/status` reports `Active` / advertising; Wi-Fi STA and saved config remain intact.

### 1D — Concurrency Guard (`HTTP 409`) & `UploadWindow` Idle Expiry
1. While a non-streaming OTA operation (for example, a pull-OTA or `checkOnBoot` in `Checking` / `Downloading`) is in progress, fire a second request from another terminal:
   ```bash
   curl -i -X POST http://$DEVICE_IP/api/ota -H 'Content-Type: application/json' -d '{"action":"install"}'
   ```
   - **Pass Criteria:** Second request returns **HTTP `409`** (`"OTA update already in progress"`); the primary transfer completes uninterrupted.
   - **Single-worker `httpd` note (`#359` Option A):** Because `httpd` runs a **single worker task** (no second worker added on no-PSRAM boards), concurrent HTTP requests arriving **during an active streaming multipart upload** may queue or time out while the worker is executing `onUpload` → `Update.write()`. The Web Portal relies on `ota.js` client-side button disabling to avoid overlapping requests during streaming uploads; non-streaming overlaps (such as submitting an upload while a pull-OTA or `checkOnBoot` is in `Checking` / `Downloading`) still return **HTTP `409`** (`"OTA update already in progress"`).
2. *(Optional timeout check)* Call `POST /api/ota {"action":"prepareUpload"}` and send no upload for **120 s**:
   - **Pass Criteria:** Device automatically writes `OtaBootResult(UploadTimeout)`, flushes `AUDIT_SYNC`, and reboots back to `BootMode::Normal` with BLE `Active` and `GET /api/ota` / `POST /api/ota {"action":"status"}` showing `lastBootOutcome: "upload_timeout"`, `lastBootError: "OTA upload window expired without upload"`, and `lastError` falling back to `lastBootError` across `checkOnBoot` and daily auto-checks until cleared by an explicit user action or successful OTA.

---

## 5. Phase 2 — Verified Rollback E2E (`app1` → `app0`)

Validates confirmation-gated rollback, partition validation, pre-reboot flushing, and return to `Version A`.

### 2A — Confirmation Gate Enforcement
```bash
curl -i -X POST http://$DEVICE_IP/api/ota -H 'Content-Type: application/json' -d '{"action":"rollback"}'
curl -i -X POST http://$DEVICE_IP/api/ota -H 'Content-Type: application/json' -d '{"action":"rollback","confirm":"yes"}'
```
- **Pass Criteria:** Both return **HTTP `403`**; device stays on `app1` (`Version B`).

### 2B — Execute Rollback (`app1` → `app0`)
```bash
curl -i -X POST http://$DEVICE_IP/api/ota -H 'Content-Type: application/json' -d '{"action":"rollback","confirm":"ROLLBACK"}'
```
- **Pass Criteria:**
  - `POST /api/ota {"action":"rollback","confirm":"ROLLBACK"}` validates the predecessor snapshot and calls `esp_ota_set_boot_partition()` **synchronously before** responding (returning HTTP `409` on eligibility failure or `500` on boot-partition switch error — never `200` on failure).
  - Returns **HTTP `200`** (`{"status":"ok"}`) only after the boot partition update succeeds, followed by `AUDIT_SYNC`, `_preRebootHook`, 500 ms delay, and `esp_restart()`.
  - After reconnect, `GET /api/system` reports **`ota_running_partition == "app0"`** and **`firmware_version == "<Version A>"`**.
  - Wi-Fi STA, BLE advertising, and persisted config are intact.
  - Because manual rollback clears the `"ota_rollback"` NVS snapshot, issuing a second rollback request immediately after reboot returns **HTTP `409`** instead of ping-ponging back to `app1`.

### 2C — Optional: Bootloader Automatic Rollback (`ESP_OTA_IMG_PENDING_VERIFY`)
To prove ESP-IDF's hardware watchdog / unblessed-image fallback:
1. Build and sign a throwaway test firmware that calls `esp_restart()` in `setup()` before `markAppValid()` runs.
2. Upload it via `POST /api/ota/upload` into `app1`.
- **Pass Criteria:** Device boots `app1`, resets before blessing, bootloader marks `app1` aborted (`ESP_OTA_IMG_ABORTED`), and automatically reverts to **`app0`** (`Version A`) without bricking.

---

## 6. Phase 3 — Two-Step Live HTTPS Pull-OTA (`app0` → `app1`, `BootMode::OtaMaintenance`) — Track 2

Closes **`#103`**, **`#226`**, **`#321`**, and **`#341`** (live TLS in `BootMode::OtaMaintenance` with `bleInUse() == false`, `CONFIG_MBEDTLS_EXTERNAL_MEM_ALLOC=y`, and `CONFIG_SPIRAM_TRY_ALLOCATE_WIFI_LWIP=y`).

**Prep:**
1. Device is running `Version A` on `app0`, channel `"beta"`.
2. Cut, build, sign, and publish **Version B** interactively with [`scripts/deploy_release.py`](../../scripts/deploy_release.py) (or pass `--passphrase-env OTA_SIGN_PASS` when running via `key-manager` / session-cached env):
   ```bash
   python3 scripts/deploy_release.py \
     --private-key <path/to/private.pem> \
     --passphrase-env OTA_SIGN_PASS \
     --local --build \
     --boards esp32s3nano_ble_ota \
     --security-version 1 \
     --repo cblabs-org/esp32-app-foundation-releases \
     --releases-dir ./releases
   ```
3. Inspect the published `manifest.json` and confirm `channels.beta.version`, `securityVersion: 1`, asset `"board": "esp32s3nano_ble_ota"`, `size`, `sha256`, and HTTPS URLs are populated, with `manifest.json.sig` beside it.

### 3A — Step 1: Non-Flashing Update Check (`BootMode::Normal`)
Test both REST and Web Portal UI:
```bash
curl -i -X POST http://$DEVICE_IP/api/ota/check
curl -s -X POST http://$DEVICE_IP/api/ota -H 'Content-Type: application/json' -d '{"action":"status"}' | jq .
```
Also open `http://$DEVICE_IP/` → OTA tab → click **Check for Updates**.
- **Pass Criteria:**
  - `manifest.json` + `manifest.json.sig` fetched over HTTPS and RSA-verified inside `BootMode::Normal`.
  - Status returns `state: "idle"`, `update_available: true`, `available_version: "<Version B>"`, `available_channel: "beta"`, `available_size > 0`.
  - **Device does NOT reboot, download firmware, or touch flash.**
  - Portal renders the available version cleanly without UI or escaping defects.

### 3B — Step 2: Explicit Install via Maintenance Boot (`app0` → `app1`)
```bash
curl -i -X POST http://$DEVICE_IP/api/ota -H 'Content-Type: application/json' -d '{"action":"install"}'
```
*(Or click **Confirm Install** in the portal OTA tab and watch the progress bar across the maintenance reboot.)*
- **Pass Criteria:**
  - `POST /api/ota` returns **HTTP `202`** (`{"status":"rebooting_for_ota"}`) and restarts into `BootMode::OtaMaintenance`.
  - Serial logs:
    1. `OTA Maintenance Boot active (intent=pull)` with `bleInUse() == false` (BLE `Disabled`, `DataManager` and consumer modules skipped).
    2. Wi-Fi STA connects (within the 45 s `OTA_MAINT_WIFI_TIMEOUT_MS` deadline), manifest fetched & RSA-verified, board asset matched, `ConfigManifest` snapshot saved.
    3. TLS handshake succeeds via `OTA_CA_BUNDLE` or `esp_crt_bundle` with maximum unfragmented DRAM headroom (`dram_min` stays comfortably positive, zero OOM or TWDT resets).
    4. **Gate 3** validates `esp_app_desc_t.version == <Version B>` from the first 288 bytes.
    5. Asset `size`, streaming `SHA-256`, and RSA-2048 signature all pass; `Update.end(true)` commits `app1`; clean reboot to `BootMode::Normal`.
  - Post-reboot (`BootMode::Normal`):
    - `GET /api/system` reports **`ota_running_partition == "app1"`** and **`firmware_version == "<Version B>"`**.
    - Serial confirms `markAppValid()` succeeded only after returning to `BootMode::Normal`.
    - `GET /api/ble/status` confirms BLE returned to `Active` and advertising.

---

## 7. Phase 4 — Maintenance Boot DRAM Headroom & Failure Recovery (`app1` → `app0`) — Track 2

Validates **`#341`** (`bleInUse() == false` pre-`setup()` DRAM gain of ~70+ KB in `BootMode::OtaMaintenance`, clean `PullUpdate` flash back to `app0`, and automatic fallback to `BootMode::Normal` with `OtaBootResult` populated on failure/timeout).

### 4A — Verify Maintenance Boot DRAM Delta (`Normal` vs `OtaMaintenance`)
1. Record baseline `dram_free_bytes` and `dram_max_alloc_bytes` in `BootMode::Normal` (with BLE active):
   ```bash
   curl -s -X POST http://$DEVICE_IP/api/ota -H 'Content-Type: application/json' -d '{"action":"status"}' | jq '{otaMaintenanceMode, dram_free_bytes, dram_max_alloc_bytes}'
   ```
2. Trigger `prepareUpload` and query status while in `BootMode::OtaMaintenance`:
   ```bash
   curl -s -X POST http://$DEVICE_IP/api/ota -H 'Content-Type: application/json' -d '{"action":"prepareUpload"}'
   # Poll until otaMaintenanceMode == true, then inspect DRAM:
   curl -s -X POST http://$DEVICE_IP/api/ota -H 'Content-Type: application/json' -d '{"action":"status"}' | jq '{otaMaintenanceMode, otaBootIntent, dram_free_bytes, dram_max_alloc_bytes}'
   ```
- **Pass Criteria:**
  - `otaMaintenanceMode == true` and `otaBootIntent == "upload"`.
  - `dram_free_bytes` increases by **~70+ KB** compared to `BootMode::Normal` (BT controller ROM/BSS freed by `bleInUse() == false` plus NimBLE host/worker skipped), with zero NimBLE tasks running.
  - Wait for the 120 s idle window to expire (or reboot cleanly) and confirm return to `BootMode::Normal` with BLE `Active`.

### 4B — Happy Path Pull-OTA (`app1` → `app0`, Version B → Version C)
Publish **Version C** with `deploy_release.py`, then trigger:
```bash
curl -i -X POST http://$DEVICE_IP/api/ota -H 'Content-Type: application/json' -d '{"action":"install"}'
```
- **Pass Criteria:**
  - Device reboots into `BootMode::OtaMaintenance`, downloads and verifies Gate 3, SHA-256, and RSA-2048 cleanly, writes into `app0`, and reboots into `BootMode::Normal`.
  - Post-reboot: `ota_running_partition == "app0"`, `firmware_version == "<Version C>"`, and **`GET /api/ble/status` shows BLE is `Active` & advertising again**.

### 4C — Maintenance-Boot Failure & Timeout Recovery (`OtaBootResult`)
Verify that failures and timeouts inside `BootMode::OtaMaintenance` never strand the device without BLE:
1. Force a Pull-OTA failure after entering `BootMode::OtaMaintenance` (e.g., temporarily point a staging manifest asset URL to a 404 or bad signature, or temporarily disable the AP/upstream router during `PullUpdate` so the **45 s** `OTA_MAINT_WIFI_TIMEOUT_MS` expires).
- **Pass Criteria:**
  - Maintenance boot logs `failMaintenanceBoot_()`, writes `OtaBootResult` (`Failed` or `WifiTimeout`) + `AUDIT_SYNC`, and calls `esp_restart()`.
  - Device returns cleanly to `BootMode::Normal` on `app0` with **`GET /api/ble/status` reporting `Active`**.
  - `GET /api/ota` and `POST /api/ota {"action":"status"}` report `otaMaintenanceMode: false`, `state: "error"`, `lastBootOutcome` (`"failed"` or `"wifi_timeout"`), `lastBootError`, and `lastError` (falling back to `lastBootError` whenever no transient `_lastOtaError` is set). Under Option A, these fields survive `checkOnBoot` and daily automatic checks until cleared by an explicit user action or successful OTA (and all three are omitted once cleared).

---

## 8. Phase 5 — Multi-Channel Switching & Downgrade Persistence (`#104`) — Track 2

Ensure `manifest.json` contains distinct releases on two channels (for example `beta` vs `rc` or `stable` vs `beta`).

### 5A — Channel Allowlist Validation
```bash
curl -i -X POST http://$DEVICE_IP/api/ota -H 'Content-Type: application/json' -d '{"action":"setChannel","channel":"nightly"}'
```
- **Pass Criteria:** Returns **HTTP `400`** (allowlist is strictly `stable`, `beta`, `rc`, `dev`).

### 5B — Failed Channel Switch Must NOT Persist `_lastCheckedChannel`
1. Switch to the target channel (`POST /api/ota {"action":"setChannel","channel":"rc"}`).
2. Temporarily disrupt network/asset availability so `POST /api/ota {"action":"install"}` fails.
3. Restore connectivity and run `POST /api/ota/check`.
- **Pass Criteria:** `updateAvailable` is still `true` (proving `_lastCheckedChannel` was **not** prematurely updated on failure, so retries are not locked out).

### 5C — Successful Channel Switch Across Reboot
1. Run `POST /api/ota {"action":"install"}` → installs target channel build and reboots into the alternate partition.
2. After reboot, run `POST /api/ota/check` again.
- **Pass Criteria:** Second check returns `updateAvailable: false` (proves `_lastCheckedChannel` persisted cleanly on success and does not re-flash in an infinite loop).

---

## 9. Phase 6 — Policy, Security & Observability Spot-Checks

1. **Updates Disabled Guard:**
   - `POST /api/ota {"action":"setUpdatesEnabled","updatesEnabled":false}` → `POST /api/ota {"action":"install"}` fails cleanly with `"Firmware updates disabled"`.
   - Re-enable (`"updatesEnabled": true`).
2. **Non-Destructive Anti-Rollback Check (`securityVersion`):**
   - Optional on a staging manifest: sign a manifest with `"securityVersion": 0` while device runs `SECURITY_VERSION=1`.
   - `POST /api/ota/check` rejects pre-download with serial log `SECURITY ABORT: Manifest securityVersion 0 < stored 1`.
3. **Audit Trail Persistence:**
   ```bash
   curl -s http://$DEVICE_IP/api/system/audit | jq .
   ```
   - **Pass Criteria:** Contains persisted `ota` audit events across reboots (`manual_upload_failed`, `manual_upload_complete`, `pipeline_start`, `rollback`, etc.).
4. **MCP Tool Verification (`#320`):**
   - Call `ota_check_now` via MCP and confirm it returns structured update availability JSON without triggering a flash or overflowing the Serial/HTTP buffer.

---

## 10. Sign-Off Matrix & Cleanup

| Phase | Partition Transition | Key Issues Verified | Status |
| :--- | :--- | :--- | :---: |
| 0 — Baseline & Fresh Rollback 409 | `app0` | Partition/telemetry baseline | ☐ |
| 1 — Manual Signed Upload (`prepareUpload` → `UploadWindow`) | `app0` → `app1` | Normal-boot 409 gate, session continuity, RSA fail-closed, 120 s timeout recovery, 409 concurrency | ☐ |
| 2 — Verified Rollback | `app1` → `app0` | Rollback token, `canRollback()`, config survival | ☐ |
| 3 — Live HTTPS Pull-OTA (`BootMode::OtaMaintenance`) | `app0` → `app1` | `#103`, `#226`, `#321`, `#341` (PSRAM TLS + maintenance boot), Gate 3, SHA-256 | ☐ |
| 4 — Maintenance DRAM Headroom & Failure Recovery | `app1` → `app0` | `#341` (+~70 KB DRAM via `bleInUse() == false`, `OtaBootResult` recovery) | ☐ |
| 5 — Multi-Channel Switch & Persistence | `app0` ↔ `app1` | `#104` (allowlist, failed retry, post-reboot persistence) | ☐ |
| 6 — Policy, Anti-Rollback & Audit/MCP | — | `updatesEnabled`, `securityVersion`, `AUDIT_SYNC`, `#320` | ☐ |

### Post-Test Cleanup
- If you ran Track 2 with temporary pre-releases, prune any throwaway bench releases/tags you do not want public.
- Once Track 2 is green, close `#103` and `#104`, and run Track 3 on Echenon (`ex3-waveshare-nano`) to validate the real consumer binary and active-ride `setDeferralCheck` hook.
