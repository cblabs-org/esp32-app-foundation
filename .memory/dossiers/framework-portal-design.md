# framework-portal-design

## Invariants & contracts

### [docseed-187ffc06] One accent (Material Blue `#2196F3`) + semantic green/red/amber + neutral greys. Light + `[data-theme="dark"]`.
`invariant · kind: semantic · anchors: web · source_doc: .agents/skills/framework-portal-design/SKILL.md · evidence: doc:.agents/skills/framework-portal-design/SKILL.md`

### [docseed-4899604f] This is the **web portal served from an ESP32 chip** — mobile-first, 480px column, size-constrained (HTML/CSS/JS embedded in firmware flash). Keep output small: system fonts, inline SVG, no frameworks.
`invariant · kind: semantic · anchors: web · source_doc: .agents/skills/framework-portal-design/SKILL.md · evidence: doc:.agents/skills/framework-portal-design/SKILL.md`

### [docseed-9c6ced95] No built-in framework logo — the framework ships text-only by default. Never invent a framework logo. Consumer applications may drop `web/favicon.svg`, `web/favicon.ico`, `web/icon-192.png`, `web/icon-512.png`, optional `web/brand-icon.svg`, and optional `web/manifest.webmanifest` in their `web/` directory to auto-serve icons and display a 24–28px icon next to `#portal-title` (precedence: `...
`invariant · kind: semantic · anchors: web · source_doc: .agents/skills/framework-portal-design/SKILL.md · evidence: doc:.agents/skills/framework-portal-design/SKILL.md`

### [docseed-e11ab732] Icons: Feather (2px stroke, 24px, currentColor) in `assets/icons/`.
`invariant · kind: semantic · anchors: web · source_doc: .agents/skills/framework-portal-design/SKILL.md · evidence: doc:.agents/skills/framework-portal-design/SKILL.md`

### [docseed-f15616bf] Destructive actions use armed / type-to-confirm patterns; feedback is short and factual.
`invariant · kind: semantic · anchors: web · source_doc: .agents/skills/framework-portal-design/SKILL.md · evidence: doc:.agents/skills/framework-portal-design/SKILL.md`

## Procedures / Recipes

### [docseed-0a94b792] Rebrand by overriding `--primary`, the title text (`app.setAppName()`), and optional `web/` icon assets; every fragment reads the semantic tokens in `styles.css`.
`recipe · kind: procedural · anchors: web · source_doc: .agents/skills/framework-portal-design/SKILL.md · evidence: doc:.agents/skills/framework-portal-design/SKILL.md`
