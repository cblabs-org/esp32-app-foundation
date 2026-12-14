# Consumer Portal Branding & Icon Assets

Place your application's branding icon and PWA assets directly in `web/`. At build time, `scripts/portalBuilder.py` automatically gzip-compresses every file in `web/` (skipping dotfiles and `*.md` files) into `include/portal_assets/` and `WebServerManager` serves them from PROGMEM with deterministic ETags — **zero C++ route boilerplate required**.

## Supported Asset Conventions

| File in `web/` | Served URL | MIME Type | Purpose |
|---|---|---|---|
| `favicon.svg` | `/favicon.svg` | `image/svg+xml` | Modern scalable browser-tab icon and default header icon fallback |
| `favicon.ico` | `/favicon.ico` | `image/x-icon` | Legacy browser-tab fallback (returns `204 No Content` when omitted) |
| `icon-192.png` | `/icon-192.png` | `image/png` | iOS `apple-touch-icon`, Android PWA icon, final header icon fallback |
| `icon-512.png` | `/icon-512.png` | `image/png` | High-resolution PWA splash / install icon |
| `brand-icon.svg` | `/brand-icon.svg` | `image/svg+xml` | Optional dedicated portal header icon (when distinct from `favicon.svg`) |
| `manifest.webmanifest` | `/manifest.webmanifest` | `application/manifest+json` | Optional PWA web app manifest (only `manifest.webmanifest` is auto-linked) |

> **Note:** Custom `web/manifest.json` files (such as standalone sub-app PWAs) are still compiled to `include/portal_assets/manifest_json.hpp`, and are **never** auto-served or auto-injected into the main portal `<head>`.

## Header Brand Icon Precedence & C++ Opt-Out

`GET /api/app` advertises `"brand_icon"` automatically using this precedence order:

1. `web/brand-icon.svg` → `/brand-icon.svg`
2. `web/favicon.svg` → `/favicon.svg`
3. `web/icon-192.png` → `/icon-192.png`

To override or suppress the header icon in C++ (`setup()`, before `app.begin()`):

```cpp
// Suppress the header icon while keeping browser favicons & PWA tags:
app.setBrandIcon("");

// Or point the header icon at a custom asset URL:
app.setBrandIcon("/custom-logo.svg");
```

## Light & Dark Theme Contrast

The portal supports light (`#ffffff`), dark (`#121212`), and system-auto themes. Design `favicon.svg` / `brand-icon.svg` on a **self-contained rounded tile or high-contrast badge** (like the starter `#0F172A` tile in `favicon.svg`) so the icon remains crisp against both `#ffffff` and `#121212` header backgrounds without needing separate light/dark image files.

## Regenerating PNG and ICO Assets from `favicon.svg`

After replacing `web/favicon.svg` with your own artwork, regenerate `icon-192.png`, `icon-512.png`, and `favicon.ico`:

### Option A: `rsvg-convert` + ImageMagick (`magick`)

```bash
rsvg-convert -w 192 -h 192 web/favicon.svg -o web/icon-192.png
rsvg-convert -w 512 -h 512 web/favicon.svg -o web/icon-512.png
magick -background none web/favicon.svg -define icon:auto-resize=16,32,48 web/favicon.ico
```

### Option B: Inkscape + ImageMagick

```bash
inkscape web/favicon.svg --export-type=png --export-width=192 --export-filename=web/icon-192.png
inkscape web/favicon.svg --export-type=png --export-width=512 --export-filename=web/icon-512.png
magick web/icon-192.png -define icon:auto-resize=16,32,48 web/favicon.ico
```
