# modules/TimeManager

## Invariants & contracts

### [docseed-10654b57] **DHCP NTP (RFC 2132 Option 42):** `TimeManager` enables `esp_sntp_servermode_dhcp` when `dhcpNtp` is `true` and dynamically re-populates cleared trailing SNTP slots with configured static fallback servers (`_ntpServer1`–`_ntpServer3`) when DHCP returns fewer than 3 servers or none.
`invariant · kind: semantic · anchors: modules/TimeManager/TimeManager.hpp · source_doc: docs/developer/using-optional-modules.md · evidence: doc:docs/developer/using-optional-modules.md`

### [docseed-1f39dd64] **Precedence, Streaming Lookup & Zero Flash Wear:** Option `100` (`PCode`, direct POSIX TZ rule) takes precedence over Option `101` (`TCode`, IANA name), which is resolved by streaming `/timezones.json` on LittleFS using fixed 256-byte stack buffers. Discovered DHCP NTP servers and timezones live strictly in RAM and **never** overwrite persisted fallback config in `/mod/time.json`.
`invariant · kind: semantic · anchors: modules/TimeManager/TimeManager.hpp, src/main.cpp, sample-app/src/main.cpp, template-app/src/main.cpp · source_doc: docs/developer/using-optional-modules.md · evidence: doc:docs/developer/using-optional-modules.md`

### [docseed-4d825fa3] **Zero Flash Wear Invariant**: `TimeManager::serializeConfig()` writes **only** persisted fallback settings (`timezone`, `posix`, `ntpServer1`, `ntpServer2`, `ntpServer3`, `dhcpNtp`, `dhcpTz`) to `/mod/time.json`. Runtime DHCP Option 42/100/101 discoveries (`activeTimezone`, `activePosix`, `dhcpNtpServers`) remain strictly in RAM and never trigger LittleFS writes.
`contract · kind: semantic · anchors: modules/TimeManager/TimeManager.hpp · source_doc: docs/developer/config-system.md · evidence: doc:docs/developer/config-system.md`

### [docseed-5fb56b0f] **Time Sync:** Initialize asynchronous NTP synchronization via `TimeManager` if present.
`invariant · kind: semantic · anchors: modules/TimeManager/TimeManager.hpp · source_doc: docs/design_specification.md · evidence: doc:docs/design_specification.md`

### [docseed-6f29d918] **Non-Goal — DHCP Option 2 Exclusion:** RFC 2132 Option 2 (`Time Offset`) supplies only a static UTC offset in seconds with no DST transition rules and is superseded by RFC 4833; it is intentionally **not** implemented.
`invariant · kind: semantic · anchors: modules/TimeManager/TimeManager.hpp, src/main.cpp, sample-app/src/main.cpp, template-app/src/main.cpp · source_doc: docs/developer/using-optional-modules.md · evidence: doc:docs/developer/using-optional-modules.md`

### [docseed-8c82d855] **DHCP Timezone (RFC 4833 Options 100 & 101):** [include/lwip_dhcp_tz_hooks.h](../../include/lwip_dhcp_tz_hooks.h) injects `LWIP_DHCP_OPTION_TZ_PCODE` (`100`) and `LWIP_DHCP_OPTION_TZ_TCODE` (`101`) into LwIP's Option 55 Parameter Request List. Because LwIP invokes `lwip_dhcp_on_extra_option()` on the TCPIP task thread, `TimeManager.cpp` stages the raw ASCII payload into a `portMUX_TYPE` spinlo...
`invariant · kind: semantic · anchors: modules/TimeManager/TimeManager.hpp, include/lwip_dhcp_tz_hooks.h · source_doc: docs/developer/using-optional-modules.md · evidence: doc:docs/developer/using-optional-modules.md`

### [docseed-8d90f14b] **REST Contract (`/api/time/config`):** `GET /api/time/config` returns both persisted fallback fields (`timezone`, `posix`, `ntpServer1..3`, `dhcpNtp`, `dhcpTz`) and runtime effective/DHCP telemetry (`activeTimezone`, `activePosix`, `dhcpNtpActive`, `dhcpNtpServers`, `dhcpTzActive`, `dhcpTzSource`, `configured`, `syncStatus`, `localTime`). `POST /api/time/config` updates persisted settings (`ti...
`contract · kind: semantic · anchors: modules/TimeManager/TimeManager.hpp, src/main.cpp, sample-app/src/main.cpp, template-app/src/main.cpp · source_doc: docs/developer/using-optional-modules.md · evidence: doc:docs/developer/using-optional-modules.md`

### [docseed-c14af0d2] `TimeManager` schema `v1 -> v2` (`TimeManager.cpp:375-394`, `#320`/`#322`) migrates cleanly via `migrateConfig()`, defaulting `dhcpNtp = true` and setting `dhcpTz = !manualTzConfigured`.
`contract · kind: semantic · anchors: modules/TimeManager/TimeManager.hpp · source_doc: docs/release-audits/v1.0.0-beta.1.md · evidence: doc:docs/release-audits/v1.0.0-beta.1.md`

### [docseed-d490182e] **`v1` → `v2` migration (`TimeManager::migrateConfig`)**:
`contract · kind: semantic · anchors: modules/TimeManager/TimeManager.hpp · source_doc: docs/developer/config-system.md · evidence: doc:docs/developer/config-system.md`

### [docseed-ee822e49] **Schema v2 & Telemetry:** `TimeManager` uses Schema v2 (`dhcpNtp`, `dhcpTz`; `v1` migrates with `dhcpNtp=true` and `dhcpTz = !manualTzConfigured`), exposes `/api/time/config` (`activeTimezone`, `activePosix`, `dhcpNtp*`, `dhcpTz*`), and populates `time_dhcp_*` fields in MCP `system_info`.
`contract · kind: semantic · anchors: modules/TimeManager/TimeManager.hpp · source_doc: .agents/skills/framework-expert/SKILL.md · evidence: doc:.agents/skills/framework-expert/SKILL.md`

### [docseed-f481cbdb] `CONFIG_LWIP_HOOK_DHCP_EXTRA_OPTION_DEFAULT=y` — emits `__weak lwip_dhcp_on_extra_option()` in `lwip_default_hooks.c` so `TimeManager` overrides it strongly when `WITH_TIME` is enabled while `-UWITH_TIME` builds continue linking cleanly.
`invariant · kind: semantic · anchors: modules/TimeManager/TimeManager.hpp · source_doc: docs/developer/build-system.md · evidence: doc:docs/developer/build-system.md`

## Procedures / Recipes

### [docseed-4e7c4037] **RFC Precedence, Threading & Zero Flash Wear:** Option 42 fills leading SNTP slots while `TimeManager` preserves static `_ntpServer1..3` fallback servers in cleared trailing slots. For timezone, RFC 4833 Option `100` (`PCode`, direct POSIX) takes precedence over Option `101` (`TCode`, IANA name resolved by streaming `/timezones.json` on LittleFS). LwIP hook callbacks run on the TCPIP thread in...
`recipe · kind: procedural · anchors: modules/TimeManager/TimeManager.hpp · source_doc: .agents/skills/framework-expert/SKILL.md · evidence: doc:.agents/skills/framework-expert/SKILL.md`
