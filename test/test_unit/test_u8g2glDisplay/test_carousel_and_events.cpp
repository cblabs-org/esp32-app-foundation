/*
 * ESP32 App Foundation (c) 2026 CB Labs
 *
 * https://github.com/cblabs-org/esp32-app-foundation
 *
 * SPDX-License-Identifier: Apache-2.0
 *
 * Module: test/test_unit/test_u8g2glDisplay/test_carousel_and_events.cpp
 * Description: Unit tests for U8G2GLCarouselEngine, U8G2GLScreensaverController,
 *              all 7 SystemScreens controllers, and deferred EventBus dispatch
 *              on U8G2GLDisplayModule.
 */

#include <gtest/gtest.h>

#include <cstdint>
#include <cstring>
#include <ctime>

#include "U8G2GLDisplay.hpp"
#include "EventBus.hpp"
#include "Application.hpp"
#include "interfaces/IPrecondition.hpp"
#include "test_native_u8g2_hooks.h"

namespace {

uint32_t s_nowMs = 0;
uint32_t mockTick() { return s_nowMs; }

class FakeScreen : public IU8G2GLScreen {
public:
    explicit FakeScreen(const char* name, u8g2gl_screen* scr = nullptr)
        : _name(name), _scr(scr) {}

    u8g2gl_screen* screen() override { return _scr; }
    const u8g2gl_screen* screen() const override { return _scr; }
    bool isExpired() const override { return expired; }
    bool canAdvance() const override { return allowAdvance; }
    const char* getScreenName() const override { return _name; }
    void onActivate() override { ++activateCount; }
    void onDeactivate() override { ++deactivateCount; }

    bool expired = false;
    bool allowAdvance = true;
    int activateCount = 0;
    int deactivateCount = 0;

private:
    const char* _name;
    u8g2gl_screen* _scr;
};

class CarouselAndEventsTest : public ::testing::Test {
protected:
    void SetUp() override {
        s_nowMs = 0;
        g_native_u8g2_use_256x64 = 1;
        native_u8g2_reset_counters();
        ui_init();
    }
};

} // namespace

// =============================================================================
// U8G2GLCarouselEngine
// =============================================================================

TEST_F(CarouselAndEventsTest, CarouselAddRemoveClearSuspendShowNextPrev) {
    U8G2GLCarouselEngine car;
    FakeScreen s1("One"), s2("Two"), s3("Three");

    car.add(nullptr);
    car.add(&s1);
    car.add(&s1); // duplicate ignored
    car.add(&s2);
    car.add(&s3);
    EXPECT_EQ(car.screenCount(), 3);
    EXPECT_TRUE(car.contains(&s2));
    EXPECT_EQ(car.currentScreen(), &s1);
    EXPECT_EQ(car.activeIndex(), 0);

    car.nextScreen(100);
    EXPECT_EQ(car.currentScreen(), &s2);
    EXPECT_EQ(s1.deactivateCount, 1);
    EXPECT_EQ(s2.activateCount, 1);

    car.previousScreen(200);
    EXPECT_EQ(car.currentScreen(), &s1);

    car.show(&s3, 300);
    EXPECT_EQ(car.currentScreen(), &s3);
    EXPECT_EQ(car.activeIndex(), 2);

    car.setInterval(1000);
    car.suspend();
    EXPECT_TRUE(car.isSuspended());
    car.tick(5000);
    EXPECT_EQ(car.currentScreen(), &s3);

    car.resume();
    EXPECT_FALSE(car.isSuspended());
    car.tick(5000);
    EXPECT_EQ(car.currentScreen(), &s1);

    EXPECT_TRUE(car.remove(&s2));
    EXPECT_FALSE(car.contains(&s2));
    EXPECT_EQ(car.screenCount(), 2);

    car.clear();
    EXPECT_EQ(car.screenCount(), 0);
    EXPECT_EQ(car.currentScreen(), nullptr);
    EXPECT_EQ(car.activeIndex(), -1);
}

TEST_F(CarouselAndEventsTest, CarouselBoundedHoldAndExpirationEviction) {
    U8G2GLCarouselEngine car;
    FakeScreen s1("Hold"), s2("Next"), s3("Expiring");
    s1.allowAdvance = false;

    car.setInterval(1000);
    car.setMaxHoldMs(500);
    car.add(&s1);
    car.add(&s2);
    car.add(&s3);

    // At interval (1000 ms), s1 holds rotation.
    car.tick(1000);
    EXPECT_EQ(car.currentScreen(), &s1);

    // Within interval + maxHold (1500 ms), s1 still holds.
    car.tick(1500);
    EXPECT_EQ(car.currentScreen(), &s1);

    // Past interval + maxHold (1501 ms), forced advance to s2.
    car.tick(1501);
    EXPECT_EQ(car.currentScreen(), &s2);

    // Mark active screen expired: evicted immediately on next tick.
    s2.expired = true;
    car.tick(1600);
    EXPECT_FALSE(car.contains(&s2));
    EXPECT_EQ(car.currentScreen(), &s3);
}

// =============================================================================
// U8G2GLScreensaverController
// =============================================================================

TEST_F(CarouselAndEventsTest, ScreensaverFullSleepLifecycleAndWake) {
    NativeU8G2Display display(U8G2_R0);
    display.begin();

    ScreensaverScreenController scr;
    U8G2GLScreensaverController ss;
    ss.setScreen(&scr);
    ss.setTickSource(&mockTick);
    ss.setDimTimeout(1000);
    ss.setBlankTimeout(3000);
    ss.setDimLevel(5);
    ss.setPolicy(U8G2GLScreensaverPolicy::FullSleep);
    ss.setClockFontSize(3);

    s_nowMs = 10000;
    ss.resetActivity();

    ss.tick(10999, display, 200, 256, 64);
    EXPECT_FALSE(ss.isDimmed());
    EXPECT_FALSE(ss.isBlanked());

    ss.tick(11000, display, 200, 256, 64);
    EXPECT_TRUE(ss.isDimmed());
    EXPECT_FALSE(ss.isBlanked());
    EXPECT_TRUE(scr.isActive());
    EXPECT_EQ(g_u8g2_last_contrast, 5);

    const int16_t x0 = ss.getClockX();
    ss.tick(11150, display, 200, 256, 64);
    EXPECT_NE(ss.getClockX(), x0);

    ss.tick(13000, display, 200, 256, 64);
    EXPECT_TRUE(ss.isBlanked());
    EXPECT_EQ(g_u8g2_last_power_save, 1);

    ss.resetActivity();
    ss.tick(13010, display, 200, 256, 64);
    EXPECT_FALSE(ss.isDimmed());
    EXPECT_FALSE(ss.isBlanked());
    EXPECT_FALSE(scr.isActive());
    EXPECT_EQ(g_u8g2_last_power_save, 0);
    EXPECT_EQ(g_u8g2_last_contrast, 200);
}

TEST_F(CarouselAndEventsTest, ScreensaverDimOnlyForceTimeoutWraparoundAndTime) {
    NativeU8G2Display display(U8G2_R0);
    display.begin();

    U8G2GLScreensaverController ss;
    ss.setTickSource(&mockTick);
    ss.setDimTimeout(500);
    ss.setBlankTimeout(1000);
    ss.setPolicy(U8G2GLScreensaverPolicy::DimOnly);

    // millis() wraparound: activity near UINT32_MAX, tick past 0.
    s_nowMs = 0xFFFFFF00U;
    ss.resetActivity();
    ss.tick(0x00000200U, display, 180, 256, 64);
    EXPECT_TRUE(ss.isDimmed());
    EXPECT_FALSE(ss.isBlanked());

    // DimOnly never blanks even far past blankTimeout.
    ss.tick(0x00002000U, display, 180, 256, 64);
    EXPECT_TRUE(ss.isDimmed());
    EXPECT_FALSE(ss.isBlanked());

    // forceTimeout() triggers immediate dim/blank on next tick.
    ss.setPolicy(U8G2GLScreensaverPolicy::FullSleep);
    ss.resetActivity();
    s_nowMs = 50000;
    ss.tick(s_nowMs, display, 180, 256, 64);
    EXPECT_FALSE(ss.isActive());

    ss.forceTimeout();
    ss.tick(s_nowMs, display, 180, 256, 64);
    EXPECT_TRUE(ss.isDimmed());
    ss.tick(s_nowMs, display, 180, 256, 64);
    EXPECT_TRUE(ss.isBlanked());

    // Clock font size clamp and local day seconds unknown guard.
    ss.setClockFontSize(0);
    EXPECT_EQ(ss.getClockFontSize(), 1);
    ss.setClockFontSize(9);
    EXPECT_EQ(ss.getClockFontSize(), 3);

    EXPECT_EQ(U8G2GLScreensaverController::computeLocalDaySeconds(0), U8G2GL_TIME_UNKNOWN);
    EXPECT_LT(U8G2GLScreensaverController::computeLocalDaySeconds(1700000000), 86400U);
}

// =============================================================================
// SystemScreens
// =============================================================================

TEST_F(CarouselAndEventsTest, BootAndConfiguringAndOtaAndErrorAndGateControllers) {
    // Boot splash -> loading
    BootScreenController boot("MyApp", 3000);
    boot.setTickSource(&mockTick);
    s_nowMs = 100;
    boot.activate("1.2.3");
    EXPECT_FALSE(boot.isLoading());
    EXPECT_STREQ(ui_subject_sys_app_title.get(), "MyApp");
    EXPECT_STREQ(ui_subject_sys_boot_version.get(), "v1.2.3");
    EXPECT_FALSE(ui_subject_sys_boot_loading.get());

    s_nowMs = 3100;
    boot.setStatus("Starting...", 0.75f);
    EXPECT_TRUE(boot.isLoading());
    EXPECT_TRUE(ui_subject_sys_boot_loading.get());
    EXPECT_EQ(ui_subject_sys_boot_progress.get(), 75);
    EXPECT_STREQ(ui_subject_sys_boot_status.get(), "Starting...");
    boot.setComplete();
    EXPECT_TRUE(boot.isExpired());

    // Configuring prefixes & overflow "+N more"
    ConfiguringScreenController cfg;
    cfg.updatePrecondition("Wifi", Cause::Met, Severity::Transient, true, PreconditionRole::Startup);
    cfg.updatePrecondition("Ntp", Cause::Connecting, Severity::Transient, false, PreconditionRole::Startup);
    cfg.updatePrecondition("Mqtt", Cause::NotConfigured, Severity::NeedsUser, false, PreconditionRole::Operational);
    cfg.updatePrecondition("Dep", Cause::DependencyUnmet, Severity::Blocked, false, PreconditionRole::Operational);
    cfg.updatePrecondition("Unk", Cause::Indeterminate, Severity::Persistent, false, PreconditionRole::Operational);
    cfg.setConnectionInfo("HomeNet", "http://192.168.1.42");

    EXPECT_EQ(cfg.getStartupCount(), 2);
    EXPECT_EQ(cfg.getStartupMetCount(), 1);
    EXPECT_EQ(cfg.getTotalPreconditions(), 5);
    EXPECT_EQ(ui_subject_sys_cfg_progress.get(), 50);
    EXPECT_STREQ(ui_subject_sys_cfg_row_0.get(), "* Wifi");
    EXPECT_STREQ(ui_subject_sys_cfg_row_1.get(), "~ Ntp");
    EXPECT_STREQ(ui_subject_sys_cfg_row_2.get(), "+3 more");
    EXPECT_STREQ(ui_subject_sys_cfg_footer.get(), "http://192.168.1.42");

    // OTA success expires immediately; failure holds for kFailureTimeoutMs.
    OtaProgressScreenController ota;
    ota.setTickSource(&mockTick);
    ota.setProgress(0.42f, "Downloading");
    EXPECT_EQ(ui_subject_sys_ota_progress.get(), 42);
    EXPECT_FALSE(ota.isExpired());
    ota.setComplete(true);
    EXPECT_TRUE(ota.isExpired());

    s_nowMs = 10000;
    ota.setComplete(false);
    EXPECT_STREQ(ui_subject_sys_ota_status.get(), "FAILED");
    EXPECT_FALSE(ota.isExpired());
    s_nowMs = 10000 + OtaProgressScreenController::kFailureTimeoutMs - 1;
    EXPECT_FALSE(ota.isExpired());
    s_nowMs = 10000 + OtaProgressScreenController::kFailureTimeoutMs;
    EXPECT_TRUE(ota.isExpired());

    // WiFi Wizard
    WiFiWizardScreenController wizard;
    wizard.configure("ESP32-AP", "192.168.4.1");
    EXPECT_STREQ(ui_subject_sys_wifi_ssid.get(), "SSID: ESP32-AP");
    EXPECT_STREQ(ui_subject_sys_wifi_url.get(), "visit: http://192.168.4.1");

    // Error fatal vs non-fatal
    ErrorScreenController err;
    err.showError("Fatal", "Disk bad", "", true);
    EXPECT_TRUE(err.isFatal());
    err.dismiss();
    EXPECT_FALSE(err.isExpired());
    err.showError("Warn", "Retry", "E01", false);
    EXPECT_FALSE(err.isFatal());
    EXPECT_STREQ(ui_subject_sys_error_code.get(), "E01");
    err.dismiss();
    EXPECT_TRUE(err.isExpired());

    // Gate helper
    GateHelperScreenController gate;
    gate.configure("MQTT", "Enter host", "192.168.1.10");
    EXPECT_STREQ(ui_subject_sys_gate_title.get(), "MQTT");
    EXPECT_STREQ(ui_subject_sys_gate_help.get(), "Enter host");
    EXPECT_STREQ(ui_subject_sys_gate_url.get(), "http://192.168.1.10");
}

// =============================================================================
// Deferred EventBus Dispatch
// =============================================================================

TEST_F(CarouselAndEventsTest, DeferredEventBusDispatchHandlesAllTopics) {
    s_nowMs = 1000;
    EventBus bus;
    U8G2GLDisplayModule display(nullptr, nullptr, &mockTick);
    display.getScreensaver().setEnabled(false);
    display.begin(&bus);
    ASSERT_FALSE(display.isFaultMode());

    // app.configuring (WiFi wizard) is deferred until tick()
    AppConfiguringPayload wifiCfg{};
    wifiCfg.preconditionName = PreconditionNames::WIFI_STATION;
    wifiCfg.severity = Severity::NeedsUser;
    wifiCfg.hostname = "SetupAP";
    wifiCfg.deviceIP = "192.168.4.1";
    wifiCfg.helpText = "Connect WiFi";
    bus.publish(ApplicationEvents::APP_CONFIGURING, &wifiCfg);
    EXPECT_STREQ(display.visibleScreen()->getScreenName(), "SYS: Boot");

    s_nowMs += 50;
    display.tick(s_nowMs);
    EXPECT_STREQ(display.visibleScreen()->getScreenName(), "SYS: WiFi Wizard");
    EXPECT_TRUE(display.getCarousel().isSuspended());

    // app.configuring (generic gate helper)
    AppConfiguringPayload gateCfg{};
    gateCfg.preconditionName = "MQTT Broker";
    gateCfg.severity = Severity::NeedsUser;
    gateCfg.hostname = "esp32";
    gateCfg.deviceIP = "192.168.1.50";
    gateCfg.helpText = "Configure broker";
    bus.publish(ApplicationEvents::APP_CONFIGURING, &gateCfg);
    s_nowMs += 50;
    display.tick(s_nowMs);
    EXPECT_STREQ(display.visibleScreen()->getScreenName(), "SYS: Gate Helper");

    // precondition.health updates configuring screen
    PreconditionHealthPayload pre{};
    pre.name = "MQTT Broker";
    pre.role = PreconditionRole::Operational;
    pre.cause = Cause::Met;
    pre.severity = Severity::Transient;
    pre.everMet = true;
    bus.publish(ApplicationEvents::PRECONDITION_HEALTH, &pre);
    s_nowMs += 50;
    display.tick(s_nowMs);

    // data.source.health accepted cleanly without crashing
    DataSourceHealthPayload ds{};
    ds.name = "WeatherAPI";
    ds.state = SourceHealthState::Healthy;
    bus.publish(ApplicationEvents::DATA_SOURCE_HEALTH, &ds);
    s_nowMs += 50;
    display.tick(s_nowMs);

    // display.message switches modal to boot screen with status text
    DisplayMessagePayload msg{"Hello World", 0};
    bus.publish(U8G2GLDisplayEvents::DISPLAY_MESSAGE, &msg);
    s_nowMs += 50;
    display.tick(s_nowMs);
    EXPECT_STREQ(display.visibleScreen()->getScreenName(), "SYS: Boot");
    EXPECT_STREQ(ui_subject_sys_boot_status.get(), "Hello World");

#ifdef WITH_OTA
    // ota.progress shows OTA modal and clears on success
    ApplicationEvents::OtaProgressPayload otaProg{0.55f, "Flashing", false, false};
    bus.publish(ApplicationEvents::OTA_PROGRESS, &otaProg);
    s_nowMs += 50;
    display.tick(s_nowMs);
    EXPECT_STREQ(display.visibleScreen()->getScreenName(), "SYS: OTA Progress");
    EXPECT_EQ(ui_subject_sys_ota_progress.get(), 55);

    ApplicationEvents::OtaProgressPayload otaDone{1.0f, "Done", true, true};
    bus.publish(ApplicationEvents::OTA_PROGRESS, &otaDone);
    s_nowMs += 50;
    display.tick(s_nowMs);
    EXPECT_STREQ(display.visibleScreen()->getScreenName(), "SYS: Configuring");
#endif

    // app.running clears modal/base and resumes carousel
    bus.publish(ApplicationEvents::APP_RUNNING, nullptr);
    s_nowMs += 50;
    display.tick(s_nowMs);
    EXPECT_FALSE(display.getCarousel().isSuspended());
    EXPECT_EQ(display.visibleScreen(), nullptr);
}

TEST_F(CarouselAndEventsTest, DisplayMessageReopensBootScreenAfterClear) {
    s_nowMs = 1000;
    EventBus bus;
    U8G2GLDisplayModule display(nullptr, nullptr, &mockTick);
    display.getScreensaver().setEnabled(false);
    display.bootstrapHardware();
    display.begin(&bus);
    ASSERT_FALSE(display.isFaultMode());

    display.clearStatus();
    EXPECT_TRUE(display.getBootScreen().isExpired());
    EXPECT_EQ(display.visibleScreen(), nullptr);

    // DISPLAY_MESSAGE during splash / after clearStatus() must reopen BootScreen
    // and show status immediately (sys_boot_loading == true).
    DisplayMessagePayload msg{"Reopened message", 0};
    bus.publish(U8G2GLDisplayEvents::DISPLAY_MESSAGE, &msg);
    s_nowMs += 50;
    display.tick(s_nowMs);
    EXPECT_EQ(display.visibleScreen(), &display.getBootScreen());
    EXPECT_FALSE(display.getBootScreen().isExpired());
    EXPECT_TRUE(ui_subject_sys_boot_loading.get());
    EXPECT_STREQ(ui_subject_sys_boot_status.get(), "Reopened message");
}

TEST_F(CarouselAndEventsTest, ReportStatusReopensBootScreenAfterClear) {
    s_nowMs = 1000;
    EventBus bus;
    U8G2GLDisplayModule display(nullptr, nullptr, &mockTick);
    display.getScreensaver().setEnabled(false);
    display.bootstrapHardware();
    display.begin(&bus);
    ASSERT_FALSE(display.isFaultMode());

    display.clearStatus();
    EXPECT_TRUE(display.getBootScreen().isExpired());
    EXPECT_EQ(display.visibleScreen(), nullptr);

    // reportStatus() after clearStatus() must reopen BootScreen cleanly.
    display.reportStatus("Post-boot status", 0.5f);
    s_nowMs += 50;
    display.tick(s_nowMs);
    EXPECT_EQ(display.visibleScreen(), &display.getBootScreen());
    EXPECT_FALSE(display.getBootScreen().isExpired());
    EXPECT_STREQ(ui_subject_sys_boot_status.get(), "Post-boot status");
    EXPECT_EQ(ui_subject_sys_boot_progress.get(), 50);
}

TEST_F(CarouselAndEventsTest, ClearModalWhileDimmedPreservesDimContrast) {
    s_nowMs = 1000;
    U8G2GLDisplayModule display(nullptr, nullptr, &mockTick);
    display.setBrightness(200);
    display.getScreensaver().setDimTimeout(500);
    display.getScreensaver().setBlankTimeout(5000);
    display.getScreensaver().setDimLevel(7);
    display.begin();
    ASSERT_FALSE(display.isFaultMode());

    display.clearStatus();

    // Advance past dimTimeout so the display enters the dimmed state.
    s_nowMs = 1500;
    display.tick(s_nowMs);
    ASSERT_TRUE(display.getScreensaver().isActive());
    ASSERT_TRUE(display.isDimmed());
    EXPECT_EQ(g_u8g2_last_contrast, 7);

    // showModal() schedules a wake on the next tick, so _screensaver.isActive()
    // is still true when clearModal() runs immediately afterward; clearModal()
    // must NOT clobber the dim contrast back to _brightness (200).
    FakeScreen tempModal("TempModal");
    display.showModal(&tempModal);
    ASSERT_TRUE(display.getScreensaver().isActive());

    display.clearModal();
    EXPECT_EQ(tempModal.deactivateCount, 1);
    EXPECT_TRUE(display.getScreensaver().isActive());
    EXPECT_EQ(g_u8g2_last_contrast, 7);
}
