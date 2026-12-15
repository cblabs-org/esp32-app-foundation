# web

## Invariants & contracts

### [docseed-0b622cba] `web/favicon.ico` → served at `/favicon.ico` (`image/x-icon`; returns `204 No Content` when omitted)
`invariant · kind: semantic · anchors: web · source_doc: docs/developer/extending-the-web-portal.md · evidence: doc:docs/developer/extending-the-web-portal.md`

### [docseed-46306d05] `web/favicon.svg` → served at `/favicon.svg` (`image/svg+xml`)
`invariant · kind: semantic · anchors: web · source_doc: docs/developer/extending-the-web-portal.md · evidence: doc:docs/developer/extending-the-web-portal.md`

### [docseed-4ec9cd11] `web/brand-icon.svg` → optional dedicated header icon at `/brand-icon.svg` (when distinct from `favicon.svg`)
`invariant · kind: semantic · anchors: web · source_doc: docs/developer/extending-the-web-portal.md · evidence: doc:docs/developer/extending-the-web-portal.md`

### [docseed-5eba1b84] `web/icon-512.png` → served at `/icon-512.png` (`image/png`)
`invariant · kind: semantic · anchors: web · source_doc: docs/developer/extending-the-web-portal.md · evidence: doc:docs/developer/extending-the-web-portal.md`

### [docseed-78862147] `web/manifest.webmanifest` → optional `<link rel="manifest">` at `/manifest.webmanifest` (custom `web/manifest.json` files are left untouched for app-owned sub-pages)
`invariant · kind: semantic · anchors: web · source_doc: docs/developer/extending-the-web-portal.md · evidence: doc:docs/developer/extending-the-web-portal.md`

### [docseed-7925611b] **Delivering a tab script (canonical): the gzip+PROGMEM pipeline.** A tab's JavaScript is served over an HTTP route your module registers in `registerRoutes()`. The **canonical** way to deliver it — for framework modules *and consuming apps* — is the framework's gzip+PROGMEM asset pipeline, the same one used for `app.js` and friends: Put the script in a `web/` directory: `modules/<Name>/web...
`invariant · kind: semantic · anchors: web · source_doc: docs/developer/extending-the-web-portal.md · evidence: doc:docs/developer/extending-the-web-portal.md`

### [docseed-c0e5be13] `web/icon-192.png` → served at `/icon-192.png` (`image/png`, used as `<link rel="apple-touch-icon">`)
`invariant · kind: semantic · anchors: web · source_doc: docs/developer/extending-the-web-portal.md · evidence: doc:docs/developer/extending-the-web-portal.md`
