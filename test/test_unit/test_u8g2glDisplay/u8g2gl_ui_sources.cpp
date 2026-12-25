/*
 * ESP32 App Foundation (c) 2026 CB Labs
 *
 * https://github.com/cblabs-org/esp32-app-foundation
 *
 * SPDX-License-Identifier: Apache-2.0
 *
 * Module: test/test_unit/test_u8g2glDisplay/u8g2gl_ui_sources.cpp
 * Description: Thin unity-build wrapper compiling the real committed generated
 *              U8G2GLUI sources inside [env:native] without modifying
 *              platformio.ini (lib_extra_dirs wiring is deferred to PR-381).
 */

#include "../../../uidesign/ssd1322-256x64/u8g2gl/generated/ui.cpp"
#include "../../../uidesign/ssd1322-256x64/u8g2gl/generated/ui_fonts.cpp"
#include "../../../uidesign/ssd1322-256x64/u8g2gl/generated/ui_images.cpp"
#include "../../../uidesign/ssd1322-256x64/u8g2gl/generated/ui_screen_diagnostics.cpp"
#include "../../../uidesign/ssd1322-256x64/u8g2gl/generated/ui_screen_sys_boot.cpp"
#include "../../../uidesign/ssd1322-256x64/u8g2gl/generated/ui_screen_sys_configuring.cpp"
#include "../../../uidesign/ssd1322-256x64/u8g2gl/generated/ui_screen_sys_error.cpp"
#include "../../../uidesign/ssd1322-256x64/u8g2gl/generated/ui_screen_sys_gate_helper.cpp"
#include "../../../uidesign/ssd1322-256x64/u8g2gl/generated/ui_screen_sys_ota.cpp"
#include "../../../uidesign/ssd1322-256x64/u8g2gl/generated/ui_screen_sys_screensaver.cpp"
#include "../../../uidesign/ssd1322-256x64/u8g2gl/generated/ui_screen_sys_wifi_wizard.cpp"
#include "../../../uidesign/ssd1322-256x64/u8g2gl/generated/ui_styles.cpp"
#include "../../../uidesign/ssd1322-256x64/u8g2gl/generated/ui_subjects.cpp"
