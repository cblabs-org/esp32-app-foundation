/*
 * ESP32 App Foundation (c) 2026 CB Labs
 *
 * https://github.com/cblabs-org/esp32-app-foundation
 *
 * SPDX-License-Identifier: Apache-2.0
 *
 * Module: test/render/main.cpp
 * Description: Standalone host render harness exercising all 8 contracted
 *              U8G2GL screens (+ variants) and U8G2GLFaultScreen through real
 *              U8g2 2.36.18 and real cblabs-org/u8g2gl#runtime-v1.0.0.
 *              Asserts non-blank output, exact buffer geometry, ASCII " | "
 *              pipe separator glyph rendering with u8g2_font_helvR08_tr on
 *              diagnostics_connected, and byte-level determinism across
 *              repeated renders.
 */

#include "ui.hpp"

#include <U8g2lib.h>

#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <functional>
#include <string>
#include <vector>

#include "HostEnvironment.hpp"
#include "WifiManager.hpp"
#include "U8G2GLScreensaverController.hpp"
#include "screens/DiagnosticsScreen.hpp"
#include "screens/SystemScreens.hpp"
#include "screens/U8G2GLFaultScreen.hpp"

namespace fs = std::filesystem;

#ifndef U8G2_PINNED_VERSION
#define U8G2_PINNED_VERSION "unknown"
#endif
#ifndef U8G2_SOURCE_DESCRIPTION
#define U8G2_SOURCE_DESCRIPTION "unknown"
#endif
#ifndef U8G2GL_PINNED_SHA
#define U8G2GL_PINNED_SHA "unknown"
#endif
#ifndef U8G2GL_SOURCE_DESCRIPTION
#define U8G2GL_SOURCE_DESCRIPTION "unknown"
#endif
#ifndef HARNESS_DEFAULT_BUILD_VERSION
#define HARNESS_DEFAULT_BUILD_VERSION "0.0.12-harness"
#endif

static constexpr int kWidth256 = 256;
static constexpr int kHeight64 = 64;
static constexpr size_t kBufferBytes256x64 = 2048;

static constexpr int kWidth128 = 128;
static constexpr size_t kBufferBytes128x64 = 1024;

static uint32_t harnessTickCb() {
    return static_cast<uint32_t>(hostEnvironment().millis);
}

static void initDisplayState(U8G2& display) {
    display.begin();
    display.setDrawColor(1);
    display.setFontMode(1);
    display.setFontRefHeightAll();
    display.setFontPosTop();
    display.setContrast(255);
    display.setFlipMode(0);
}

class HostDisplay256x64 : public U8G2 {
public:
    HostDisplay256x64() : U8G2() {
        u8g2_Setup_ssd1322_nhd_256x64_f(&u8g2, U8G2_R0, u8x8_byte_empty, u8x8_dummy_cb);
        initDisplayState(*this);
    }
};

class HostDisplay128x64 : public U8G2 {
public:
    HostDisplay128x64() : U8G2() {
        u8g2_Setup_ssd1306_i2c_128x64_noname_f(&u8g2, U8G2_R0, u8x8_byte_empty, u8x8_dummy_cb);
        initDisplayState(*this);
    }
};

static std::vector<uint8_t> copyTileBuffer(U8G2& display) {
    const size_t bytes =
        8u * static_cast<size_t>(display.getBufferTileWidth()) *
        static_cast<size_t>(display.getBufferTileHeight());
    const uint8_t* ptr = display.getBufferPtr();
    return std::vector<uint8_t>(ptr, ptr + bytes);
}

static bool pixelLit(const std::vector<uint8_t>& buf, int width, int x, int y) {
    const size_t idx = static_cast<size_t>(y / 8) * static_cast<size_t>(width) + static_cast<size_t>(x);
    return ((buf[idx] >> (y % 8)) & 1u) != 0u;
}

static int countLit(const std::vector<uint8_t>& buf, int width, int height) {
    int count = 0;
    for (int y = 0; y < height; ++y) {
        for (int x = 0; x < width; ++x) {
            if (pixelLit(buf, width, x, y)) {
                ++count;
            }
        }
    }
    return count;
}

static int countLitInRect(const std::vector<uint8_t>& buf,
                          int width,
                          int x0, int y0,
                          int x1, int y1) {
    int count = 0;
    for (int y = y0; y < y1; ++y) {
        for (int x = x0; x < x1; ++x) {
            if (pixelLit(buf, width, x, y)) {
                ++count;
            }
        }
    }
    return count;
}

static bool writePbm(const fs::path& path, const std::vector<uint8_t>& buf, int width, int height) {
    FILE* file = std::fopen(path.string().c_str(), "wb");
    if (!file) {
        return false;
    }
    std::fprintf(file, "P4\n%d %d\n", width, height);
    for (int y = 0; y < height; ++y) {
        for (int xByte = 0; xByte < width / 8; ++xByte) {
            uint8_t packed = 0;
            for (int bit = 0; bit < 8; ++bit) {
                if (pixelLit(buf, width, xByte * 8 + bit, y)) {
                    packed |= static_cast<uint8_t>(0x80u >> bit);
                }
            }
            std::fputc(packed, file);
        }
    }
    std::fclose(file);
    return true;
}

static void renderScreenFull(U8G2& display, u8g2gl_screen* scr) {
    display.clearBuffer();
    u8g2gl_set_active_screen(scr);
    if (scr != nullptr) {
        scr->dirty = true;
    }
    ui_handler(display);
}

static void resetEnv(unsigned long ms = 10000UL) {
    HostEnvironment& env = hostEnvironment();
    env.millis = ms;
    env.wifiConnected = false;
    env.apMode = false;
    env.hostname = "esp32-foundation";
    env.ssid.clear();
    env.localIP.clear();
    env.freeHeapBytes = 278UL * 1024UL;
    env.buildVersion = HARNESS_DEFAULT_BUILD_VERSION;
}

struct FrameSpec {
    const char* name;
    int width;
    int height;
    size_t expectedBytes;
    int minLitPixels;
    std::function<std::vector<uint8_t>()> render;
};

struct FrameSummary {
    std::string name;
    int width = 0;
    int height = 0;
    size_t bufferBytes = 0;
    int litPixels = 0;
    bool deterministic = false;
};

static bool verifyAsciiPipeSeparator(HostDisplay256x64& display,
                                     const std::vector<uint8_t>& connectedFrame,
                                     int& outSepLitPixels,
                                     int& outPipeAddedPixels) {
    display.setFont(u8g2_font_helvR08_tr);
    const bool hasGlyph = u8g2_IsGlyph(display.getU8g2(), '|') != 0;
    if (!hasGlyph) {
        std::fprintf(stderr, "FAIL: u8g2_font_helvR08_tr is missing glyph '|'\n");
        return false;
    }

    // diag_wifi label in screen_diagnostics.xml: x=4, y=19, w=248, h=11
    constexpr int kDiagWifiX = 4;
    constexpr int kDiagWifiY0 = 19;
    constexpr int kDiagWifiY1 = 30;

    const char* prefix = "MyNetwork ";
    const char* prefixWithPipe = "MyNetwork |";
    const int sepX0 = kDiagWifiX + static_cast<int>(display.getUTF8Width(prefix));
    const int sepX1 = kDiagWifiX + static_cast<int>(display.getUTF8Width(prefixWithPipe));

    outSepLitPixels = countLitInRect(connectedFrame, kWidth256, sepX0, kDiagWifiY0, sepX1, kDiagWifiY1);

    // Confirm '|' specifically adds lit pixels vs spaces only at the exact same position.
    display.clearBuffer();
    display.drawUTF8(kDiagWifiX, kDiagWifiY0, "MyNetwork | 192.168.1.42");
    const int withPipeLit = countLit(copyTileBuffer(display), kWidth256, kHeight64);

    display.clearBuffer();
    display.drawUTF8(kDiagWifiX, kDiagWifiY0, "MyNetwork   192.168.1.42");
    const int spacesOnlyLit = countLit(copyTileBuffer(display), kWidth256, kHeight64);

    outPipeAddedPixels = withPipeLit - spacesOnlyLit;

    std::printf("  [sep] diagnostics_connected ASCII '|' glyph=present sep_x=[%d,%d) sep_lit=%d pipe_added_px=%d\n",
                sepX0, sepX1, outSepLitPixels, outPipeAddedPixels);

    if (sepX1 <= sepX0) {
        std::fprintf(stderr, "FAIL: ASCII '|' advance width is zero (sep_x=[%d,%d))\n", sepX0, sepX1);
        return false;
    }
    if (outSepLitPixels <= 0) {
        std::fprintf(stderr, "FAIL: no lit pixels in ASCII '|' separator region [%d,%d) x [%d,%d)\n",
                     sepX0, sepX1, kDiagWifiY0, kDiagWifiY1);
        return false;
    }
    if (outPipeAddedPixels <= 0) {
        std::fprintf(stderr, "FAIL: ASCII '|' did not add lit pixels vs spaces only (delta=%d)\n",
                     outPipeAddedPixels);
        return false;
    }
    return true;
}

static bool writeSummaryJson(const fs::path& path,
                             const std::vector<FrameSummary>& summaries,
                             int sepLitPixels,
                             int pipeAddedPixels) {
    FILE* file = std::fopen(path.string().c_str(), "wb");
    if (!file) {
        return false;
    }
    std::fprintf(file, "{\n");
    std::fprintf(file, "  \"u8g2_version\": \"%s\",\n", U8G2_PINNED_VERSION);
    std::fprintf(file, "  \"u8g2_source\": \"%s\",\n", U8G2_SOURCE_DESCRIPTION);
    std::fprintf(file, "  \"u8g2gl_pinned_sha\": \"%s\",\n", U8G2GL_PINNED_SHA);
    std::fprintf(file, "  \"u8g2gl_source\": \"%s\",\n", U8G2GL_SOURCE_DESCRIPTION);
    std::fprintf(file, "  \"ascii_pipe_check\": {\"glyph_present\": true, \"sep_lit_pixels\": %d, \"pipe_added_pixels\": %d},\n",
                 sepLitPixels, pipeAddedPixels);
    std::fprintf(file, "  \"frames\": [\n");
    for (size_t i = 0; i < summaries.size(); ++i) {
        const auto& s = summaries[i];
        std::fprintf(file,
                     "    {\"name\": \"%s\", \"width\": %d, \"height\": %d, \"buffer_bytes\": %zu, "
                     "\"lit_pixels\": %d, \"deterministic\": %s}%s\n",
                     s.name.c_str(), s.width, s.height, s.bufferBytes,
                     s.litPixels, s.deterministic ? "true" : "false",
                     (i + 1 < summaries.size()) ? "," : "");
    }
    std::fprintf(file, "  ]\n}\n");
    std::fclose(file);
    return true;
}

static void renderDiagnosticsScenario(HostDisplay256x64& display,
                                      bool connected,
                                      bool apMode,
                                      const char* hostname,
                                      const char* ssid,
                                      const char* ip,
                                      unsigned long uptimeMs,
                                      size_t freeHeapBytes) {
    resetEnv(uptimeMs);
    HostEnvironment& env = hostEnvironment();
    env.wifiConnected = connected;
    env.apMode = apMode;
    env.hostname = hostname ? hostname : "";
    env.ssid = ssid ? ssid : "";
    env.localIP = ip ? ip : "";
    env.freeHeapBytes = freeHeapBytes;

    DiagnosticsScreen screen;
    WifiManager wifi;
    screen.configure(&wifi);
    screen.tick(static_cast<uint32_t>(uptimeMs));
    renderScreenFull(display, screen.screen());
}

int main(int argc, char** argv) {
    fs::path outDir = "tmp/render-out";
    for (int i = 1; i < argc; ++i) {
        if (std::strcmp(argv[i], "--out") == 0 && i + 1 < argc) {
            outDir = argv[++i];
        } else {
            std::fprintf(stderr, "Usage: %s [--out <dir>]\n", argv[0]);
            return 2;
        }
    }

    fs::create_directories(outDir);

    resetEnv(1000UL);
    u8g2gl_set_tick_cb(&harnessTickCb);
    ui_init();

    HostDisplay256x64 display256;
    HostDisplay128x64 display128;

    if (!ui_display_matches(display256)) {
        std::fprintf(stderr, "FAIL: ui_display_matches(256x64) returned false\n");
        return 1;
    }
    if (ui_display_matches(display128)) {
        std::fprintf(stderr, "FAIL: ui_display_matches(128x64) unexpectedly returned true\n");
        return 1;
    }

    std::vector<FrameSpec> frames = {
        {
            "sys_boot_splash", kWidth256, kHeight64, kBufferBytes256x64, 1,
            [&]() {
                resetEnv(100UL);
                BootScreenController boot("ESP32 Foundation");
                boot.setTickSource(&harnessTickCb);
                boot.activate("0.1.0-harness", "ESP32 Foundation");
                renderScreenFull(display256, boot.screen());
                return copyTileBuffer(display256);
            }
        },
        {
            "sys_boot_loading", kWidth256, kHeight64, kBufferBytes256x64, 1,
            [&]() {
                resetEnv(100UL);
                BootScreenController boot("ESP32 Foundation");
                boot.setTickSource(&harnessTickCb);
                boot.activate("0.1.0-harness", "ESP32 Foundation");
                hostEnvironment().millis = 5000UL;
                boot.setStatus("Connecting WiFi...", 0.65f);
                boot.tick(5000U);
                renderScreenFull(display256, boot.screen());
                return copyTileBuffer(display256);
            }
        },
        {
            "sys_configuring", kWidth256, kHeight64, kBufferBytes256x64, 1,
            [&]() {
                resetEnv(2000UL);
                ConfiguringScreenController cfg;
                cfg.updatePrecondition("WiFi Station", Cause::Met, Severity::Transient, true, PreconditionRole::Startup);
                cfg.updatePrecondition("NTP Sync", Cause::Connecting, Severity::Transient, false, PreconditionRole::Startup);
                cfg.updatePrecondition("MQTT Broker", Cause::NotConfigured, Severity::NeedsUser, false, PreconditionRole::Operational);
                cfg.setConnectionInfo("MyNetwork", "http://192.168.1.42");
                cfg.tick(2000U);
                renderScreenFull(display256, cfg.screen());
                return copyTileBuffer(display256);
            }
        },
        {
            "sys_wifi_wizard", kWidth256, kHeight64, kBufferBytes256x64, 1,
            [&]() {
                resetEnv(3000UL);
                WiFiWizardScreenController wizard;
                wizard.configure("ESP32-Setup-1234", "192.168.4.1");
                renderScreenFull(display256, wizard.screen());
                return copyTileBuffer(display256);
            }
        },
        {
            "sys_ota", kWidth256, kHeight64, kBufferBytes256x64, 1,
            [&]() {
                resetEnv(4000UL);
                OtaProgressScreenController ota;
                ota.setTickSource(&harnessTickCb);
                ota.setProgress(0.42f, "Downloading firmware...");
                renderScreenFull(display256, ota.screen());
                return copyTileBuffer(display256);
            }
        },
        {
            "sys_error", kWidth256, kHeight64, kBufferBytes256x64, 1,
            [&]() {
                resetEnv(5000UL);
                ErrorScreenController err;
                err.showError(
                    "FATAL ERROR",
                    "Flash verification failed after downloading OTA image; device cannot boot the new slot.",
                    "E_OTA_042",
                    true);
                renderScreenFull(display256, err.screen());
                return copyTileBuffer(display256);
            }
        },
        {
            "sys_gate_helper", kWidth256, kHeight64, kBufferBytes256x64, 1,
            [&]() {
                resetEnv(6000UL);
                GateHelperScreenController gate;
                gate.configure(
                    "MQTT Broker",
                    "Open the web portal to enter your broker hostname and credentials.",
                    "192.168.1.42");
                renderScreenFull(display256, gate.screen());
                return copyTileBuffer(display256);
            }
        },
        {
            "sys_screensaver_size1", kWidth256, kHeight64, kBufferBytes256x64, 1,
            [&]() {
                resetEnv(7000UL);
                int16_t cw = 0, ch = 0;
                U8G2GLScreensaverController::getClockDimensions(1, cw, ch);
                ui_set_sys_clock_size(1);
                ui_set_sys_clock_time(12U * 3600U + 34U * 60U + 56U);
                ui_set_sys_clock_x((kWidth256 - cw) / 2);
                ui_set_sys_clock_y((kHeight64 - ch) / 2);
                renderScreenFull(display256, &ui_screen_sys_screensaver);
                return copyTileBuffer(display256);
            }
        },
        {
            "sys_screensaver_size2", kWidth256, kHeight64, kBufferBytes256x64, 1,
            [&]() {
                resetEnv(7000UL);
                int16_t cw = 0, ch = 0;
                U8G2GLScreensaverController::getClockDimensions(2, cw, ch);
                ui_set_sys_clock_size(2);
                ui_set_sys_clock_time(12U * 3600U + 34U * 60U + 56U);
                ui_set_sys_clock_x((kWidth256 - cw) / 2);
                ui_set_sys_clock_y((kHeight64 - ch) / 2);
                renderScreenFull(display256, &ui_screen_sys_screensaver);
                return copyTileBuffer(display256);
            }
        },
        {
            "sys_screensaver_size3", kWidth256, kHeight64, kBufferBytes256x64, 1,
            [&]() {
                resetEnv(7000UL);
                int16_t cw = 0, ch = 0;
                U8G2GLScreensaverController::getClockDimensions(3, cw, ch);
                ui_set_sys_clock_size(3);
                ui_set_sys_clock_time(12U * 3600U + 34U * 60U + 56U);
                ui_set_sys_clock_x((kWidth256 - cw) / 2);
                ui_set_sys_clock_y((kHeight64 - ch) / 2);
                renderScreenFull(display256, &ui_screen_sys_screensaver);
                return copyTileBuffer(display256);
            }
        },
        {
            "diagnostics_connected", kWidth256, kHeight64, kBufferBytes256x64, 1,
            [&]() {
                renderDiagnosticsScenario(
                    display256, true, false, "esp32-foundation", "MyNetwork", "192.168.1.42",
                    (2UL * 3600UL + 14UL * 60UL + 36UL) * 1000UL, 278UL * 1024UL);
                return copyTileBuffer(display256);
            }
        },
        {
            "diagnostics_ap", kWidth256, kHeight64, kBufferBytes256x64, 1,
            [&]() {
                renderDiagnosticsScenario(
                    display256, false, true, "esp32-foundation", nullptr, nullptr,
                    42UL * 1000UL, 301UL * 1024UL);
                return copyTileBuffer(display256);
            }
        },
        {
            "diagnostics_disconnected", kWidth256, kHeight64, kBufferBytes256x64, 1,
            [&]() {
                renderDiagnosticsScenario(
                    display256, false, false, "esp32-foundation", nullptr, nullptr,
                    (3UL * 60UL + 5UL) * 1000UL, 290UL * 1024UL);
                return copyTileBuffer(display256);
            }
        },
        {
            "diagnostics_long_ssid", kWidth256, kHeight64, kBufferBytes256x64, 1,
            [&]() {
                renderDiagnosticsScenario(
                    display256, true, false, "esp32-foundation",
                    "ThisIsAVeryLongNetworkNameForOverflow1", "10.100.200.250",
                    (99UL * 3600UL + 59UL * 60UL + 59UL) * 1000UL, 4UL * 1024UL);
                return copyTileBuffer(display256);
            }
        },
        {
            "fault_screen_mismatch", kWidth128, kHeight64, kBufferBytes128x64, 1,
            [&]() {
                U8G2GLFaultScreen fault;
                fault.setFault("DISPLAY MISMATCH", "Panel mismatch: exp 256x64 got 128x64");
                fault.render(display128);
                return copyTileBuffer(display128);
            }
        },
        {
            "fault_screen_mismatch_256x64", kWidth256, kHeight64, kBufferBytes256x64, 1,
            [&]() {
                U8G2GLFaultScreen fault;
                fault.setFault("DISPLAY MISMATCH", "Panel mismatch: exp 256x64 got 128x64");
                fault.render(display256);
                return copyTileBuffer(display256);
            }
        },
    };

    std::printf("Rendering %zu frames to %s\n", frames.size(), outDir.string().c_str());

    std::vector<FrameSummary> summaries;
    std::vector<uint8_t> connectedBuf;
    int failures = 0;

    for (const auto& spec : frames) {
        const std::vector<uint8_t> first = spec.render();
        const std::vector<uint8_t> second = spec.render();

        const bool sizeOk = (first.size() == spec.expectedBytes);
        const int lit = countLit(first, spec.width, spec.height);
        const bool nonBlank = (lit >= spec.minLitPixels);
        const bool deterministic = (first == second);

        std::printf("  %-30s %3dx%-2d bytes=%4zu lit=%4d deterministic=%s\n",
                    spec.name, spec.width, spec.height, first.size(), lit,
                    deterministic ? "yes" : "NO");

        if (!sizeOk) {
            std::fprintf(stderr, "FAIL: %s buffer size %zu != expected %zu\n",
                         spec.name, first.size(), spec.expectedBytes);
            ++failures;
        }
        if (!nonBlank) {
            std::fprintf(stderr, "FAIL: %s rendered blank (lit=%d < %d)\n",
                         spec.name, lit, spec.minLitPixels);
            ++failures;
        }
        if (!deterministic) {
            std::fprintf(stderr, "FAIL: %s is not deterministic across re-render\n", spec.name);
            ++failures;
        }

        const fs::path pbmPath = outDir / (std::string(spec.name) + ".pbm");
        if (!writePbm(pbmPath, first, spec.width, spec.height)) {
            std::fprintf(stderr, "FAIL: failed to write %s\n", pbmPath.string().c_str());
            ++failures;
        }

        if (std::strcmp(spec.name, "diagnostics_connected") == 0) {
            connectedBuf = first;
        }

        summaries.push_back(FrameSummary{
            spec.name, spec.width, spec.height, first.size(), lit, deterministic
        });
    }

    int sepLitPixels = 0;
    int pipeAddedPixels = 0;
    if (connectedBuf.empty() ||
        !verifyAsciiPipeSeparator(display256, connectedBuf, sepLitPixels, pipeAddedPixels)) {
        ++failures;
    }

    if (!writeSummaryJson(outDir / "summary.json", summaries, sepLitPixels, pipeAddedPixels)) {
        std::fprintf(stderr, "FAIL: failed to write summary.json\n");
        ++failures;
    }

    if (failures > 0) {
        std::fprintf(stderr, "Render verification FAILED with %d error(s).\n", failures);
        return 1;
    }

    std::printf("Render verification PASSED (%zu frames, all deterministic and non-blank).\n",
                summaries.size());
    return 0;
}
