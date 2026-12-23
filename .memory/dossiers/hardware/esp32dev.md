# hardware/esp32dev

## Invariants & contracts

### [docseed-4a0fa697] `hardware/esp32dev/partitions.csv` — Generic ESP32-WROOM-32 (4MB flash)
`invariant · kind: semantic · anchors: hardware/esp32dev/partitions.csv · source_doc: docs/design_specification.md · evidence: doc:docs/design_specification.md`

### [docseed-61cf3eec] **Partition table** — custom partition layout (e.g., `hardware/esp32dev/partitions.csv`)
`invariant · kind: semantic · anchors: hardware/esp32dev/partitions.csv · source_doc: docs/developer/build-system.md · evidence: doc:docs/developer/build-system.md`

### [docseed-8110d310] Shrinking `config` or `storage` in `hardware/esp32dev/partitions.csv` to enlarge `app0`/`app1` is intentionally **not** done here — resizing partitions is a breaking flash layout migration for existing deployed devices.
`invariant · kind: semantic · anchors: hardware/esp32dev/partitions.csv · source_doc: docs/developer/performance-guide.md · evidence: doc:docs/developer/performance-guide.md`
