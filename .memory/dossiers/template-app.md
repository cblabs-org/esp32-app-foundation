# template-app

## Invariants & contracts

### [docseed-062230a7] Copy the entire `template-app/` directory as your project starting point
`invariant · kind: semantic · anchors: template-app · source_doc: docs/developer/sample-app-walkthrough.md · evidence: doc:docs/developer/sample-app-walkthrough.md`

### [docseed-bc084d4a] In downstream consumer projects using a `framework/` subdirectory, conditionally resolve `${CMAKE_CURRENT_LIST_DIR}/framework/include/lwip_dhcp_tz_hooks.h` (see `template-app/CMakeLists.txt`).
`invariant · kind: semantic · anchors: template-app/CMakeLists.txt · source_doc: docs/developer/build-system.md · evidence: doc:docs/developer/build-system.md`

## Procedures / Recipes

### [docseed-827eb7ef] **`[env:esp32s3nano]` 3-target PlatformIO alignment** — Synchronized `sample-app/platformio.ini:72-99` and `template-app/platformio.ini:80-104` with `platformio.ini:90-121` (`board = arduino_nano_esp32`, `upload_protocol = esptool`, `board_upload.arduino.flash_extra_images =`, `-DARDUINO_USB_MODE=1`, `-DARDUINO_USB_CDC_ON_BOOT=1`), verified with clean builds of both consumer templates. **`���...
`recipe · kind: procedural · anchors: sample-app/platformio.ini:72-99, template-app/platformio.ini:80-104, platformio.ini:90-121 · source_doc: docs/release-audits/v1.0.0-beta.1.md · evidence: doc:docs/release-audits/v1.0.0-beta.1.md`
