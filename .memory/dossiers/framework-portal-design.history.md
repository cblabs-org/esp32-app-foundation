# framework-portal-design (History)

## Invariants & contracts

### [docseed-9c6ced95] No built-in framework logo — the framework ships text-only by default. Never invent a framework logo. Consumer applications may drop `web/favicon.svg`, `web/favicon.ico`, `web/icon-192.png`, `web/icon-512.png`, optional `web/brand-icon.svg`, and optional `web/manifest.webmanifest` in their `web/` directory to auto-serve icons and display a 24–28px icon next to `#portal-title` (precedence: `...
`invariant · kind: semantic · anchors: web · source_doc: .agents/skills/framework-portal-design/SKILL.md · evidence: doc:.agents/skills/framework-portal-design/SKILL.md`

## Procedures / Recipes

### [docseed-0a94b792] Rebrand by overriding `--primary`, the title text (`app.setAppName()`), and optional `web/` icon assets; every fragment reads the semantic tokens in `styles.css`.
`recipe · kind: procedural · anchors: web · source_doc: .agents/skills/framework-portal-design/SKILL.md · evidence: doc:.agents/skills/framework-portal-design/SKILL.md`
