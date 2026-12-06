# modules/EncoderModule

## Invariants & contracts

### [docseed-bb30e6de] **Hardware init in `begin()` only:** `EncoderModule::EncoderModule()` (`EncoderModule.cpp:21`) is `= default`, creating PCNT units only in `begin()` (`EncoderModule.cpp:57-95`). `ButtonModule::ButtonModule()` (`ButtonModule.cpp:32`) is `= default`. `CrowPanel128Adapter::CrowPanel128Adapter()` (`CrowPanel128Adapter.cpp:92`) performs no peripheral initialization, and `U8G2DisplayModule::U8G2Displ...
`invariant · kind: semantic · anchors: modules/EncoderModule/EncoderModule.hpp, modules/ButtonModule/ButtonModule.hpp · source_doc: docs/release-audits/v1.0.0-beta.1.md · evidence: doc:docs/release-audits/v1.0.0-beta.1.md`
