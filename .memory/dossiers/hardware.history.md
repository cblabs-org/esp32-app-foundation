# hardware (History)

## Invariants & contracts

### [docseed-ebd47d3a] **NimBLE Must Remain Internal DRAM**: `hardware/_common/sdkconfig.ble.defaults` enforces `CONFIG_BT_NIMBLE_MEM_ALLOC_MODE_INTERNAL=y` so controller DMA and `s32c1i` atomics never touch PSRAM.
`invariant · kind: semantic · anchors: hardware/_common/sdkconfig.ble.defaults · source_doc: docs/developer/performance-guide.md · evidence: doc:docs/developer/performance-guide.md`

## Procedures / Recipes

### [docseed-83da1df8] 1. Clone the repository: `git clone https://github.com/matthewmcneill/esp32-app-foundation.git`
`recipe · kind: procedural · anchors: hardware/_TEMPLATE/board.h, platformio.ini · source_doc: docs/developer/hardware-setup.md · evidence: doc:docs/developer/hardware-setup.md`
