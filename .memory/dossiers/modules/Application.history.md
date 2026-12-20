# modules/Application (History)

## Invariants & contracts

### [docseed-11651c34] No logo — the name is set in type. Never invent one.
`invariant · kind: semantic · anchors: modules/Application/Application.hpp, include/AppFoundation.h, include/interfaces, modules · source_doc: .agents/skills/framework-portal-design/SKILL.md · evidence: doc:.agents/skills/framework-portal-design/SKILL.md`

### [docseed-204f6f63] **Matrix build:** `esp32dev` + `esp32s3nano`
`invariant · kind: semantic · anchors: modules/Application/Application.hpp, include/AppFoundation.h, include/interfaces, modules · source_doc: docs/developer/ota-update-system.md · evidence: doc:docs/developer/ota-update-system.md`

### [docseed-3fb0dd74] **Download and flash** — download firmware from the absolute URL in the manifest. Read the first 1KB chunk, validate the ESP32 magic byte (`0xE9`) and the `esp_app_desc_t` embedded version string against the expected release version (Gate 3). If the binary version doesn't match, abort before any flash writes occur. Then stream the remaining firmware in 1024-byte chunks, feeding the verifier a...
`invariant · kind: semantic · anchors: modules/Application/Application.hpp, include/AppFoundation.h, include/interfaces, modules · source_doc: docs/developer/ota-update-system.md · evidence: doc:docs/developer/ota-update-system.md`

### [docseed-c0946403] On every progress callback from the download engine (per-chunk)
`invariant · kind: semantic · anchors: modules/Application/Application.hpp, include/AppFoundation.h, include/interfaces, modules · source_doc: docs/developer/ota-update-system.md · evidence: doc:docs/developer/ota-update-system.md`

### [docseed-ef51c72f] **Verify manifest signature** (Gate 1) — download `manifest.json.sig`, verify the detached ECDSA signature. If verification fails on the learned URL, fall back to the compiled-in URL. If both fail, abort (fail-closed).
`invariant · kind: semantic · anchors: modules/Application/Application.hpp, include/AppFoundation.h, include/interfaces, modules · source_doc: docs/developer/ota-update-system.md · evidence: doc:docs/developer/ota-update-system.md`

### [docseed-f42c364c] `manifest.json` is signed and uploaded to the `manifest-latest` release on every deploy
`invariant · kind: semantic · anchors: modules/Application/Application.hpp, include/AppFoundation.h, include/interfaces, modules · source_doc: docs/developer/ota-update-system.md · evidence: doc:docs/developer/ota-update-system.md`

## Ruled out, failure signatures and gotchas

### [docseed-a70b3183] The portal header displays the `24–28px` `#portal-brand-icon` beside `#portal-title` using precedence `brand-icon.svg` → `favicon.svg` → `icon-192.png` (or text-only with zero `404`s when absent). To override or suppress the header icon in C++ (`setup()`, before `app.begin()`):
`failure-signature · kind: procedural · anchors: modules/Application/Application.hpp · source_doc: docs/developer/extending-the-web-portal.md · evidence: doc:docs/developer/extending-the-web-portal.md`

## Procedures / Recipes

### [docseed-088faaaa] **Tag a release** and let CI build the firmware: (`git tag v1.0.0`)
`recipe · kind: procedural · anchors: modules/Application/Application.hpp, include/AppFoundation.h, include/interfaces, modules · source_doc: docs/developer/ota-update-system.md · evidence: doc:docs/developer/ota-update-system.md`

### [docseed-4d67ab39] **Sign and deploy** (from your local machine): (`python scripts/deploy_release.py --tag v1.0.0`)
`recipe · kind: procedural · anchors: modules/Application/Application.hpp, include/AppFoundation.h, include/interfaces, modules · source_doc: docs/developer/ota-update-system.md · evidence: doc:docs/developer/ota-update-system.md`

### [docseed-a9089f58] Rebrand by overriding `--primary` and the title text; every fragment reads the semantic tokens in `styles.css`.
`recipe · kind: procedural · anchors: modules/Application/Application.hpp, include/AppFoundation.h, include/interfaces, modules · source_doc: .agents/skills/framework-portal-design/SKILL.md · evidence: doc:.agents/skills/framework-portal-design/SKILL.md`

### [docseed-db90a3fb] `pio run -e <board>` — compile firmware
`recipe · kind: procedural · anchors: modules/Application/Application.hpp, include/AppFoundation.h, include/interfaces, modules · source_doc: docs/developer/ota-update-system.md · evidence: doc:docs/developer/ota-update-system.md`
