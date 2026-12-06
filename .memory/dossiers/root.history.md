# root (History)

## Invariants & contracts

### [docseed-09d4708b] Agents MAY run `deploy_release.py` for `dev` tags autonomously (same autonomy as tag creation). Beta/stable deploys still require user approval.
`invariant · kind: semantic · anchors: .agents/rules/03-versioning.md · source_doc: docs/developer/versioning-policy.md · evidence: doc:docs/developer/versioning-policy.md`

### [docseed-a1dd30a6] Dev tags ARE published as GitHub pre-releases via `deploy_release.py` so that devices on the `dev` OTA channel can receive in-flight builds.
`invariant · kind: semantic · anchors: .agents/rules/03-versioning.md · source_doc: docs/developer/versioning-policy.md · evidence: doc:docs/developer/versioning-policy.md`

### [docseed-b7a22694] `PATCH` should be the *next* unreleased patch number (i.e. current stable patch + 1).
`invariant · kind: semantic · anchors: .agents/rules/03-versioning.md · source_doc: docs/developer/versioning-policy.md · evidence: doc:docs/developer/versioning-policy.md`

## Procedures / Recipes

### [docseed-1333944f] Tier 2 — Beta (`-beta.N`): `git tag v0.1.4-beta.1 && git push origin v0.1.4-beta.1`
`recipe · kind: procedural · anchors: .agents/rules/03-versioning.md · source_doc: docs/developer/versioning-policy.md · evidence: doc:docs/developer/versioning-policy.md`
