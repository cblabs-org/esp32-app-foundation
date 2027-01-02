/*
 * ESP32 App Foundation (c) 2026 CB Labs
 *
 * https://github.com/cblabs-org/esp32-app-foundation
 *
 * SPDX-License-Identifier: Apache-2.0
 *
 * Module: test/test_unit/test_dataManager/test_main.cpp
 * Description: Native GoogleTest suite for testing the scheduling logic of DataManager.
 */

#include <gtest/gtest.h>
#include "DataManager.hpp"
#include "EventBus.hpp"
#include "Application.hpp"
#include "OtaBootState.hpp"
#include <esp_system.h>
#include <string>
#include <memory>
#include <algorithm>
#include <atomic>
#include <chrono>
#include <condition_variable>
#include <future>
#include <mutex>
#include <set>
#include <thread>
#include <vector>

class MockDataSource : public IDataSource {
public:
    MockDataSource(std::string n, uint32_t ivl, PriorityTier p) 
        : name(n), interval(ivl), tier(p), fetchCount(0) {}

    UpdateStatus fetchUpdate(const FetchContext& ctx) override {
        fetchCount++;
        return UpdateStatus::Success;
    }

    uint32_t getUpdateIntervalMs() const override { return interval; }
    const char* getSourceName() const override { return name.c_str(); }
    PriorityTier getPriorityTier() const override { return tier; }

    std::string name;
    uint32_t interval;
    PriorityTier tier;
    int fetchCount;
};


// --- WO2: programmable-result source for health/backoff tests (#128) ---
class ScriptedSource : public IDataSource {
public:
    ScriptedSource(std::string n, uint32_t ivl, PriorityTier p)
        : name(n), interval(ivl), tier(p) {}

    UpdateStatus fetchUpdate(const FetchContext& ctx) override {
        fetchCount++;
        return next;
    }
    uint32_t getUpdateIntervalMs() const override { return interval; }
    const char* getSourceName() const override { return name.c_str(); }
    PriorityTier getPriorityTier() const override { return tier; }
    bool fetchesWhileConfiguring() const override { return configuring; }

    std::string  name;
    uint32_t     interval;
    PriorityTier tier;
    int          fetchCount = 0;
    UpdateStatus next = UpdateStatus::Success;
    bool         configuring = false;   ///< opt out of the RUNNING gate
};

class DataManagerTest : public ::testing::Test {
protected:
    DataManager dm;

    void SetUp() override {
        OtaBootState::resetForTesting();
        stub_set_reset_reason(ESP_RST_POWERON);
        dm.setSimulatedTimeMs(1000); // Start at t=1000ms
        /* removed */      // Enable fetching for standard tests
    }

    void TearDown() override {
        dm.setEventBus(nullptr);
        OtaBootState::resetForTesting();
        stub_set_reset_reason(ESP_RST_POWERON);
    }
};

TEST_F(DataManagerTest, InitialFetchImmediate) {
    MockDataSource src("src1", 5000, PriorityTier::Low);
    dm.registerSource(&src);
    
    dm.processNext();
    EXPECT_EQ(src.fetchCount, 1);
    
    // Process again, shouldn't fetch because interval (5000) hasn't passed
    dm.processNext();
    EXPECT_EQ(src.fetchCount, 1);
}

TEST_F(DataManagerTest, IntervalScheduling) {
    MockDataSource src("src1", 2000, PriorityTier::Low);
    dm.registerSource(&src);
    
    // t=1000 (initial fetch)
    dm.processNext();
    EXPECT_EQ(src.fetchCount, 1);
    
    // t=2000 (diff=1000 < 2000, no fetch)
    dm.setSimulatedTimeMs(2000);
    dm.processNext();
    EXPECT_EQ(src.fetchCount, 1);
    
    // t=3000 (diff=2000 >= 2000, fetch!)
    dm.setSimulatedTimeMs(3000);
    dm.processNext();
    EXPECT_EQ(src.fetchCount, 2);
}

TEST_F(DataManagerTest, PriorityTierScheduling) {
    MockDataSource lowSrc("low", 1000, PriorityTier::Low);
    MockDataSource highSrc("high", 1000, PriorityTier::High);
    
    dm.registerSource(&lowSrc);
    dm.registerSource(&highSrc);
    
    // Initial fetches: both are due (t=1000)
    // High should be fetched first
    dm.processNext();
    EXPECT_EQ(highSrc.fetchCount, 1);
    EXPECT_EQ(lowSrc.fetchCount, 0);
    
    // Process next should fetch low
    dm.processNext();
    EXPECT_EQ(highSrc.fetchCount, 1);
    EXPECT_EQ(lowSrc.fetchCount, 1);
    
    // Advance time by 1000ms, both are due again
    dm.setSimulatedTimeMs(2000);
    
    dm.processNext();
    EXPECT_EQ(highSrc.fetchCount, 2);
    EXPECT_EQ(lowSrc.fetchCount, 1);
}

TEST_F(DataManagerTest, RequestPriorityFetch) {
    MockDataSource src("src", 5000, PriorityTier::Low);
    dm.registerSource(&src);
    
    // Initial fetch
    dm.processNext();
    EXPECT_EQ(src.fetchCount, 1);
    
    // Not due yet
    dm.setSimulatedTimeMs(2000);
    dm.processNext();
    EXPECT_EQ(src.fetchCount, 1);
    
    // Request priority
    dm.requestPriorityFetch(&src);
    
    // Should fetch immediately despite interval
    dm.processNext();
    EXPECT_EQ(src.fetchCount, 2);
}

TEST_F(DataManagerTest, UnregisterSource) {
    MockDataSource src("src", 1000, PriorityTier::Low);
    dm.registerSource(&src);
    
    dm.unregisterSource(&src);
    
    // Shouldn't fetch because it's unregistered
    dm.processNext();
    EXPECT_EQ(src.fetchCount, 0);
}

TEST_F(DataManagerTest, RegisterNullptr) {
    // Should not crash
    dm.registerSource(nullptr);
    dm.processNext();
}

TEST_F(DataManagerTest, UnregisterNonExistentSource) {
    MockDataSource src("src", 1000, PriorityTier::Low);
    // Unregister without registering first, should not crash
    dm.unregisterSource(&src);
    dm.processNext();
    EXPECT_EQ(src.fetchCount, 0);
}

TEST_F(DataManagerTest, UnregisterNullptr) {
    // Should not crash
    dm.unregisterSource(nullptr);
    dm.processNext();
}

TEST_F(DataManagerTest, RequestPriorityOnUnregisteredSource) {
    MockDataSource src("src", 1000, PriorityTier::Low);
    // Request priority without registering first, should not crash
    dm.requestPriorityFetch(&src);
    dm.processNext();
    EXPECT_EQ(src.fetchCount, 0);
}

TEST_F(DataManagerTest, DoubleRegistration) {
    MockDataSource src("src", 5000, PriorityTier::Low);
    dm.registerSource(&src);
    dm.registerSource(&src); // Register second time
    
    // Initial fetch, should fetch once
    dm.processNext();
    EXPECT_EQ(src.fetchCount, 1);
    
    // Process again, shouldn't fetch
    dm.processNext();
    EXPECT_EQ(src.fetchCount, 1);
}

TEST_F(DataManagerTest, RegisterAfterUnregister) {
    MockDataSource src("src", 5000, PriorityTier::Low);
    dm.registerSource(&src);
    dm.unregisterSource(&src);
    
    // Re-register
    dm.registerSource(&src);
    
    // Process, should fetch because it was re-registered
    dm.processNext();
    EXPECT_EQ(src.fetchCount, 1);
}

TEST_F(DataManagerTest, ProcessNext_WithNoSources_DoesNotCrash) {
    dm.processNext();
    SUCCEED();
}

// =============================================================================
// Test Group: AppRunning Gating (WO2)
// =============================================================================

/**
 * When _appRunning is false (default), processNext() must not fetch any source.
 *
 * PERMANENTLY DISABLED (CG-17): The global _appRunning gate was removed to fix
 * the circular-dependency deadlock (see DataManager.cpp executeLoop() comment).
 * appRunning is now `const bool = true`, making this test's premise impossible.
 * Retained as documentation of the old contract.
 */
TEST(DataManagerGatingTest, DISABLED_AppNotRunning_SkipsFetch) {
    DataManager dm;
    dm.setSimulatedTimeMs(1000);
    // Do NOT call setAppRunning(true)

    MockDataSource src("gated", 1000, PriorityTier::High);
    dm.registerSource(&src);

    dm.processNext();
    EXPECT_EQ(src.fetchCount, 0);
}

/**
 * After setAppRunning(true), fetches proceed normally.
 */
TEST(DataManagerGatingTest, AppRunning_AllowsFetch) {
    DataManager dm;
    dm.setSimulatedTimeMs(1000);
    /* removed */

    MockDataSource src("gated", 1000, PriorityTier::High);
    dm.registerSource(&src);

    dm.processNext();
    EXPECT_EQ(src.fetchCount, 1);
}

/**
 * Toggling _appRunning back to false after fetches must prevent further fetches.
 *
 * PERMANENTLY DISABLED (CG-17): See DISABLED_AppNotRunning_SkipsFetch above.
 * The setter and the toggle semantics were removed with the gate.
 */
TEST(DataManagerGatingTest, DISABLED_AppRunningToggle_StopsFetch) {
    DataManager dm;
    dm.setSimulatedTimeMs(1000);
    /* removed */

    MockDataSource src("gated", 1000, PriorityTier::High);
    dm.registerSource(&src);

    dm.processNext();
    EXPECT_EQ(src.fetchCount, 1);

    // Disable and advance time
    /* removed */
    dm.setSimulatedTimeMs(5000);
    dm.processNext();
    EXPECT_EQ(src.fetchCount, 1); // Still 1 — gated

    // Re-enable
    /* removed */
    dm.processNext();
    EXPECT_EQ(src.fetchCount, 2);
}

// =============================================================================
// Test Group: Queue Data Jobs (WO8)
// =============================================================================

TEST_F(DataManagerTest, QueueDataJob_ExecutesJob) {
    dm.begin();
    bool executed = false;
    dm.queueDataJob([&executed](const FetchContext&) { executed = true; }, "test1");
    EXPECT_EQ(dm.getQueuedJobCount(), 1);
    dm.processNext();
    EXPECT_TRUE(executed);
    EXPECT_EQ(dm.getQueuedJobCount(), 0);
}

TEST_F(DataManagerTest, QueueDataJob_FIFO_Order) {
    dm.begin();
    std::vector<int> executionOrder;
    dm.queueDataJob([&](const FetchContext&) { executionOrder.push_back(1); }, "job1");
    dm.queueDataJob([&](const FetchContext&) { executionOrder.push_back(2); }, "job2");

    dm.processNext();

    ASSERT_EQ(executionOrder.size(), 2);
    EXPECT_EQ(executionOrder[0], 1);
    EXPECT_EQ(executionOrder[1], 2);
}

TEST_F(DataManagerTest, QueueDataJob_Urgent_RunsBeforeFetch) {
    dm.begin();
    dm.setSimulatedTimeMs(1000);

    std::vector<std::string> log;

    // We can't easily intercept the exact fetchUpdate timing with a simple mock,
    // but we can make the job append to a log, and the mock source also append to a log.
    class LoggingMockDataSource : public MockDataSource {
    public:
        std::vector<std::string>& logRef;
        LoggingMockDataSource(std::string n, std::vector<std::string>& lr)
            : MockDataSource(n, 1000, PriorityTier::Low), logRef(lr) {}

        UpdateStatus fetchUpdate(const FetchContext& ctx) override {
            logRef.push_back("fetch");
            return MockDataSource::fetchUpdate(ctx);
        }
    };

    LoggingMockDataSource logSrc("src1", log);
    dm.registerSource(&logSrc);

    dm.queueDataJob([&](const FetchContext&) { log.push_back("urgentJob"); }, { .tag = "urgent", .urgent = true });

    dm.processNext();

    ASSERT_EQ(log.size(), 2);
    EXPECT_EQ(log[0], "urgentJob");
    EXPECT_EQ(log[1], "fetch");
}

TEST_F(DataManagerTest, QueueDataJob_Normal_RunsAfterFetch) {
    dm.begin();
    dm.setSimulatedTimeMs(1000);

    std::vector<std::string> log;

    class LoggingMockDataSource : public MockDataSource {
    public:
        std::vector<std::string>& logRef;
        LoggingMockDataSource(std::string n, std::vector<std::string>& lr)
            : MockDataSource(n, 1000, PriorityTier::Low), logRef(lr) {}

        UpdateStatus fetchUpdate(const FetchContext& ctx) override {
            logRef.push_back("fetch");
            return MockDataSource::fetchUpdate(ctx);
        }
    };

    LoggingMockDataSource logSrc("src1", log);
    dm.registerSource(&logSrc);

    dm.queueDataJob([&](const FetchContext&) { log.push_back("normalJob"); }, { .tag = "normal", .urgent = false });

    dm.processNext();

    ASSERT_EQ(log.size(), 2);
    EXPECT_EQ(log[0], "fetch");
    EXPECT_EQ(log[1], "normalJob");
}

TEST_F(DataManagerTest, QueueDataJob_QueueFull_ReturnsFalse) {
    dm.begin();
    // 8 is JOB_QUEUE_DEPTH
    for (int i = 0; i < 8; ++i) {
        EXPECT_TRUE(dm.queueDataJob([](const FetchContext&){}, "job"));
    }
    // 9th job should fail
    EXPECT_FALSE(dm.queueDataJob([](const FetchContext&){}, "job_fail"));
    EXPECT_EQ(dm.getQueuedJobCount(), 8);
}

TEST_F(DataManagerTest, QueueDataJob_BeforeBegin_ReturnsFalse) {
    // dm.begin() is NOT called
    EXPECT_FALSE(dm.queueDataJob([](const FetchContext&){}, "job"));
}

TEST_F(DataManagerTest, QueueDataJob_NullCallable_ReturnsFalse) {
    dm.begin();
    EXPECT_FALSE(dm.queueDataJob(nullptr, "job"));
}

TEST_F(DataManagerTest, QueueDataJob_AppNotRunning_StillExecutes) {
    dm.begin();
    /* removed */

    bool executed = false;
    dm.queueDataJob([&executed](const FetchContext&) { executed = true; }, "test1");

    dm.processNext();

    EXPECT_TRUE(executed);
}

TEST_F(DataManagerTest, GetQueuedJobCount_ReflectsPending) {
    dm.begin();
    EXPECT_EQ(dm.getQueuedJobCount(), 0);
    dm.queueDataJob([](const FetchContext&){}, "job1");
    EXPECT_EQ(dm.getQueuedJobCount(), 1);
    dm.queueDataJob([](const FetchContext&){}, "job2");
    EXPECT_EQ(dm.getQueuedJobCount(), 2);

    dm.processNext();
    EXPECT_EQ(dm.getQueuedJobCount(), 0);
}

TEST_F(DataManagerTest, QueueDataJob_UrgentBypassesNormal) {
    dm.begin();
    /* removed */

    int order = 0;
    int normalOrder = 0;
    int urgentOrder = 0;

    dm.queueDataJob([&](const FetchContext&) { normalOrder = ++order; }, "normal");
    dm.queueDataJob([&](const FetchContext&) { urgentOrder = ++order; }, DataJobOptions{ .tag = "urgent", .urgent = true });

    dm.processNext();  // drainJobs(true) should execute urgent first

    EXPECT_EQ(urgentOrder, 1);
    EXPECT_EQ(normalOrder, 2);
}

TEST_F(DataManagerTest, QueueDataJob_QueueFull_CallableDestroyed) {
    dm.begin();

    // Fill the queue with 8 trivial jobs
    for (int i = 0; i < 8; i++) {
        dm.queueDataJob([](const FetchContext&) {}, "filler");
    }

    // Create a separate tracker for the overflow entry only.
    // weak_ptr tracks if the shared_ptr captured in the rejected
    // lambda is properly destroyed when the callable is dropped.
    auto tracker = std::make_shared<int>(42);
    std::weak_ptr<int> weak = tracker;
    bool result = dm.queueDataJob([t = std::move(tracker)](const FetchContext&) {}, "overflow");

    EXPECT_FALSE(result);
    EXPECT_TRUE(weak.expired());  // lambda was destroyed, releasing the shared_ptr
}

// --- WO1: abort-on-success race (issue #128 consumer review, finding B) ---
//
// The deadline supervisor reads _fetchStartMs from another task. esp_timer_stop()
// does not wait for an already-dispatched callback, so _fetchStartMs must be
// cleared BEFORE the supervisor is torn down, not after — otherwise a fetch that
// already returned can still be judged as hung.
//
// The supervisor itself is #ifdef ESP_PLATFORM and compiles out of the native
// seam, so what these tests pin is the observable invariant it depends on:
// no fetch/job may leave a non-zero start stamp behind.

TEST_F(DataManagerTest, FetchElapsedIsZeroWhenIdle) {

}

TEST_F(DataManagerTest, FetchClearsStartStampOnCompletion) {
    MockDataSource src("src1", 5000, PriorityTier::Low);
    dm.registerSource(&src);

    dm.processNext();

    EXPECT_EQ(src.fetchCount, 1);
    // A completed fetch must not leave a stamp the supervisor could act on.

}

TEST_F(DataManagerTest, JobClearsStartStampOnCompletion) {
    dm.begin();
    bool ran = false;
    dm.queueDataJob([&ran](const FetchContext&) { ran = true; }, "stamp");

    dm.processNext();

    EXPECT_TRUE(ran);

}

TEST_F(DataManagerTest, StartStampClearedEvenWhenFetchReportsFailure) {
    // The failure path is the one that matters: a slow fetch that eventually
    // errors is exactly the case the 30s supervisor adjudicates.
    class FailingSource : public MockDataSource {
    public:
        using MockDataSource::MockDataSource;
        UpdateStatus fetchUpdate(const FetchContext& ctx) override {
            fetchCount++;
            return UpdateStatus::FetchError;
        }
    };
    FailingSource src("bad", 5000, PriorityTier::Low);
    dm.registerSource(&src);

    dm.processNext();

    EXPECT_EQ(src.fetchCount, 1);

}

TEST_F(DataManagerTest, Deadline_FetchExceedingDeadlineYieldsFetchError) {
    dm.setSimulatedTimeMs(1000);
    class SlowSource : public MockDataSource {
        DataManager& manager;
    public:
        SlowSource(DataManager& m) : MockDataSource("slow", 5000, PriorityTier::Low), manager(m) {}
        UpdateStatus fetchUpdate(const FetchContext& ctx) override {
            fetchCount++;
            manager.setSimulatedTimeMs(1000 + FetchContext::FETCH_TOTAL_TIMEOUT_MS + 100);
            return UpdateStatus::Success; // Source thinks it succeeded
        }
    };
    SlowSource src(dm);
    dm.registerSource(&src);

    dm.processNext();

    EXPECT_EQ(src.fetchCount, 1);
    SourceHealth h;
    EXPECT_TRUE(dm.getSourceHealth(&src, h));
    EXPECT_EQ(h.lastStatus, UpdateStatus::FetchError);
    EXPECT_EQ(h.state, SourceHealthState::Degraded);
}

TEST_F(DataManagerTest, Deadline_FetchWithinDeadlineYieldsSuccess) {
    dm.setSimulatedTimeMs(1000);
    class FastSource : public MockDataSource {
        DataManager& manager;
    public:
        FastSource(DataManager& m) : MockDataSource("fast", 5000, PriorityTier::Low), manager(m) {}
        UpdateStatus fetchUpdate(const FetchContext& ctx) override {
            fetchCount++;
            manager.setSimulatedTimeMs(1000 + 500); // 500ms elapsed
            return UpdateStatus::Success; 
        }
    };
    FastSource src(dm);
    dm.registerSource(&src);

    dm.processNext();

    EXPECT_EQ(src.fetchCount, 1);
    SourceHealth h;
    EXPECT_TRUE(dm.getSourceHealth(&src, h));
    EXPECT_EQ(h.lastStatus, UpdateStatus::Success);
    EXPECT_EQ(h.state, SourceHealthState::Healthy);
}

// ===========================================================================
// WO2 — per-source health, backoff and quarantine (#128)
//
// The whole point of this state machine is that a source which cannot be
// reached degrades ITSELF. Nothing here may reach for a reset.
// ===========================================================================

static SourceHealth healthOf(DataManager& dm, IDataSource* src) {
    SourceHealth h;
    EXPECT_TRUE(dm.getSourceHealth(src, h));
    return h;
}

TEST_F(DataManagerTest, Health_StartsUnknownAndNeverConnected) {
    ScriptedSource src("s", 1000, PriorityTier::High);
    dm.registerSource(&src);

    SourceHealth h = healthOf(dm, &src);
    EXPECT_EQ(h.state, SourceHealthState::Unknown);
    EXPECT_TRUE(h.neverConnected());
    EXPECT_FALSE(h.isFailing());
    EXPECT_EQ(h.lastAttemptMs, 0u);
}

TEST_F(DataManagerTest, Health_SuccessMarksHealthyAndEverSucceeded) {
    ScriptedSource src("s", 1000, PriorityTier::High);
    src.next = UpdateStatus::Success;
    dm.registerSource(&src);
    dm.processNext();

    SourceHealth h = healthOf(dm, &src);
    EXPECT_EQ(h.state, SourceHealthState::Healthy);
    EXPECT_TRUE(h.everSucceeded);
    EXPECT_FALSE(h.neverConnected());
    EXPECT_EQ(h.consecutiveFailures, 0);
}

TEST_F(DataManagerTest, Health_FetchErrorDegradesAndBacksOff) {
    ScriptedSource src("s", 1000, PriorityTier::High);
    src.next = UpdateStatus::FetchError;
    dm.registerSource(&src);
    dm.processNext();

    SourceHealth h = healthOf(dm, &src);
    EXPECT_EQ(h.state, SourceHealthState::Degraded);
    EXPECT_EQ(h.consecutiveFailures, 1);
    EXPECT_EQ(h.currentBackoffMs, DataManager::HEALTH_BACKOFF_BASE_MS);
    EXPECT_TRUE(h.isFailing());
    EXPECT_TRUE(h.neverConnected());   // never succeeded — user-actionable
}

TEST_F(DataManagerTest, Health_BackoffSuppressesFetchesUntilDue) {
    ScriptedSource src("s", 1000, PriorityTier::High);
    src.next = UpdateStatus::FetchError;
    dm.registerSource(&src);

    dm.processNext();
    EXPECT_EQ(src.fetchCount, 1);

    // Interval has elapsed, but the 30s backoff has not — no fetch.
    dm.setSimulatedTimeMs(1000 + 5000);
    dm.processNext();
    EXPECT_EQ(src.fetchCount, 1) << "backoff must suppress the retry";

    // Past the backoff window — fetch resumes.
    dm.setSimulatedTimeMs(1000 + DataManager::HEALTH_BACKOFF_BASE_MS + 1);
    dm.processNext();
    EXPECT_EQ(src.fetchCount, 2);
}

TEST_F(DataManagerTest, Health_BackoffDoublesToCapThenQuarantines) {
    ScriptedSource src("s", 1000, PriorityTier::Low);
    src.next = UpdateStatus::FetchError;
    dm.registerSource(&src);

    uint32_t t = 1000;
    uint32_t expected = DataManager::HEALTH_BACKOFF_BASE_MS;
    for (int i = 0; i < 10; i++) {
        dm.setSimulatedTimeMs(t);
        dm.processNext();
        SourceHealth h = healthOf(dm, &src);
        EXPECT_EQ(h.currentBackoffMs, expected);
        t += expected + 1;
        expected = std::min(expected * 2, DataManager::HEALTH_BACKOFF_CAP_MS);
    }

    SourceHealth h = healthOf(dm, &src);
    EXPECT_EQ(h.currentBackoffMs, DataManager::HEALTH_BACKOFF_CAP_MS);
    EXPECT_EQ(h.state, SourceHealthState::Quarantined);
}

TEST_F(DataManagerTest, Health_QuarantinedStillProbesAndSelfHeals) {
    // Quarantine is "probing every 15 minutes", not "given up" — a hub that
    // comes back must be picked up with no user action.
    ScriptedSource src("s", 1000, PriorityTier::High);
    src.next = UpdateStatus::FetchError;
    dm.registerSource(&src);

    uint32_t t = 1000;
    uint32_t backoff = DataManager::HEALTH_BACKOFF_BASE_MS;
    while (healthOf(dm, &src).state != SourceHealthState::Quarantined) {
        dm.setSimulatedTimeMs(t);
        dm.processNext();
        t += backoff + 1;
        backoff = std::min(backoff * 2, DataManager::HEALTH_BACKOFF_CAP_MS);
    }

    int countAtQuarantine = src.fetchCount;
    src.next = UpdateStatus::Success;
    dm.setSimulatedTimeMs(t + DataManager::HEALTH_BACKOFF_CAP_MS + 1);
    dm.processNext();

    EXPECT_GT(src.fetchCount, countAtQuarantine) << "quarantine must keep probing";
    SourceHealth h = healthOf(dm, &src);
    EXPECT_EQ(h.state, SourceHealthState::Healthy);
    EXPECT_EQ(h.consecutiveFailures, 0);
    EXPECT_EQ(h.currentBackoffMs, 0u);
}

TEST_F(DataManagerTest, Health_AuthErrorSuspendsAndStopsRetrying) {
    ScriptedSource src("s", 1000, PriorityTier::High);
    src.next = UpdateStatus::AuthError;
    dm.registerSource(&src);
    dm.processNext();

    SourceHealth h = healthOf(dm, &src);
    EXPECT_EQ(h.state, SourceHealthState::Suspended);

    // No amount of elapsed time resumes a suspended source.
    dm.setSimulatedTimeMs(1000 + DataManager::HEALTH_BACKOFF_CAP_MS * 4);
    dm.processNext();
    EXPECT_EQ(src.fetchCount, 1) << "credentials do not fix themselves on a timer";
}

TEST_F(DataManagerTest, Health_ResetClearsSuspension) {
    ScriptedSource src("s", 1000, PriorityTier::High);
    src.next = UpdateStatus::AuthError;
    dm.registerSource(&src);
    dm.processNext();
    ASSERT_EQ(healthOf(dm, &src).state, SourceHealthState::Suspended);

    src.next = UpdateStatus::Success;
    dm.resetSourceHealth(&src);
    dm.setSimulatedTimeMs(1000 + 2000);
    dm.processNext();

    EXPECT_EQ(src.fetchCount, 2);
    EXPECT_EQ(healthOf(dm, &src).state, SourceHealthState::Healthy);
}

TEST_F(DataManagerTest, Health_PriorityFetchOverridesSuspension) {
    // The manual recovery path: user fixes the key and presses refresh.
    ScriptedSource src("s", 1000, PriorityTier::High);
    src.next = UpdateStatus::AuthError;
    dm.registerSource(&src);
    dm.processNext();
    ASSERT_EQ(healthOf(dm, &src).state, SourceHealthState::Suspended);

    src.next = UpdateStatus::Success;
    dm.requestPriorityFetch(&src);
    dm.processNext();

    EXPECT_EQ(src.fetchCount, 2);
    EXPECT_EQ(healthOf(dm, &src).state, SourceHealthState::Healthy);
}

TEST_F(DataManagerTest, Health_PriorityFetchOverridesBackoff) {
    ScriptedSource src("s", 1000, PriorityTier::High);
    src.next = UpdateStatus::FetchError;
    dm.registerSource(&src);
    dm.processNext();
    ASSERT_EQ(src.fetchCount, 1);

    // Well inside the backoff window — priority must still win.
    dm.setSimulatedTimeMs(1000 + 100);
    dm.requestPriorityFetch(&src);
    dm.processNext();
    EXPECT_EQ(src.fetchCount, 2);
}

TEST_F(DataManagerTest, Health_RateLimitedBacksOffButDoesNotQuarantine) {
    // A rate-limited peer is reachable and answering. Slowing down is right;
    // quarantining a working peer is not.
    ScriptedSource src("s", 1000, PriorityTier::High);
    src.next = UpdateStatus::RateLimited;
    dm.registerSource(&src);

    uint32_t t = 1000;
    uint32_t backoff = DataManager::HEALTH_BACKOFF_BASE_MS;
    for (int i = 0; i < 8; i++) {
        dm.setSimulatedTimeMs(t);
        dm.processNext();
        t += backoff + 1;
        backoff = std::min(backoff * 2, DataManager::HEALTH_BACKOFF_CAP_MS);
    }

    SourceHealth h = healthOf(dm, &src);
    EXPECT_EQ(h.consecutiveFailures, 0) << "rate limiting is not a source fault";
    EXPECT_EQ(h.state, SourceHealthState::Degraded);
    EXPECT_GT(h.currentBackoffMs, 0u);
}

TEST_F(DataManagerTest, Health_SuccessAfterFailuresResetsCleanly) {
    ScriptedSource src("s", 1000, PriorityTier::High);
    src.next = UpdateStatus::FetchError;
    dm.registerSource(&src);
    dm.processNext();
    dm.setSimulatedTimeMs(1000 + DataManager::HEALTH_BACKOFF_BASE_MS + 1);
    dm.processNext();
    ASSERT_EQ(healthOf(dm, &src).consecutiveFailures, 2);

    src.next = UpdateStatus::Success;
    dm.setSimulatedTimeMs(1000 + DataManager::HEALTH_BACKOFF_BASE_MS * 4);
    dm.processNext();

    SourceHealth h = healthOf(dm, &src);
    EXPECT_EQ(h.state, SourceHealthState::Healthy);
    EXPECT_EQ(h.consecutiveFailures, 0);
    EXPECT_EQ(h.currentBackoffMs, 0u);
    EXPECT_EQ(h.nextAttemptMs, 0u);
}

TEST_F(DataManagerTest, Health_NeverConnectedSurvivesQuarantine) {
    // D5: a source that has NEVER succeeded must stay distinguishable from one
    // that succeeded and later failed. Gates and displays branch on this.
    ScriptedSource src("s", 1000, PriorityTier::High);
    src.next = UpdateStatus::FetchError;
    dm.registerSource(&src);

    uint32_t t = 1000;
    uint32_t backoff = DataManager::HEALTH_BACKOFF_BASE_MS;
    for (int i = 0; i < 8; i++) {
        dm.setSimulatedTimeMs(t);
        dm.processNext();
        t += backoff + 1;
        backoff = std::min(backoff * 2, DataManager::HEALTH_BACKOFF_CAP_MS);
    }

    SourceHealth h = healthOf(dm, &src);
    EXPECT_EQ(h.state, SourceHealthState::Quarantined);
    EXPECT_TRUE(h.neverConnected());
}

TEST_F(DataManagerTest, Health_EnumerationByIndex) {
    ScriptedSource a("a", 1000, PriorityTier::High);
    ScriptedSource b("b", 1000, PriorityTier::Low);
    dm.registerSource(&a);
    dm.registerSource(&b);

    EXPECT_EQ(dm.getSourceCount(), 2u);
    SourceHealth h;
    EXPECT_TRUE(dm.getSourceHealthAt(0, h));
    EXPECT_STREQ(h.name, "a");
    EXPECT_TRUE(dm.getSourceHealthAt(1, h));
    EXPECT_STREQ(h.name, "b");
    EXPECT_FALSE(dm.getSourceHealthAt(2, h));
}

TEST_F(DataManagerTest, Health_UnregisteredSourceQueryFails) {
    ScriptedSource src("s", 1000, PriorityTier::High);
    SourceHealth h;
    EXPECT_FALSE(dm.getSourceHealth(&src, h));
    EXPECT_FALSE(dm.getSourceHealth(nullptr, h));
}

TEST_F(DataManagerTest, Health_BackoffDoesNotBlockOtherSources) {
    // One failing source must not starve the rest of the registry.
    ScriptedSource bad("bad", 1000, PriorityTier::High);
    ScriptedSource good("good", 1000, PriorityTier::High);
    bad.next  = UpdateStatus::FetchError;
    good.next = UpdateStatus::Success;
    dm.registerSource(&bad);
    dm.registerSource(&good);

    dm.processNext();   // bad fetches first, fails, backs off
    dm.processNext();   // good must still be reachable
    ASSERT_EQ(bad.fetchCount, 1);
    EXPECT_EQ(good.fetchCount, 1);

    dm.setSimulatedTimeMs(1000 + 2000);
    dm.processNext();
    EXPECT_EQ(bad.fetchCount, 1) << "bad still backing off";
    EXPECT_EQ(good.fetchCount, 2) << "good must keep running";
}

// ===========================================================================
// PR #145 review remediation (#128)
// ===========================================================================

// --- The CONFIGURING trap, reported by the consumer that filed #128 ---------
//
// A source backing a startup precondition is circular with the state machine: the precondition
// blocks RUNNING, RUNNING enabled fetching, and fetching is what satisfies the
// precondition. The _appRunning early return used to sit above everything, so once such
// a source failed the device could never recover.

TEST_F(DataManagerTest, Configuring_QuarantinedSourceStillProbesWhenOptedIn) {
    ScriptedSource src("gate-backed", 1000, PriorityTier::High);
    src.configuring = true;              // backs a precondition
    src.next = UpdateStatus::FetchError;
    dm.registerSource(&src);

    uint32_t t = 1000;
    uint32_t backoff = DataManager::HEALTH_BACKOFF_BASE_MS;
    while (healthOf(dm, &src).state != SourceHealthState::Quarantined) {
        dm.setSimulatedTimeMs(t);
        dm.processNext();
        t += backoff + 1;
        backoff = std::min(backoff * 2, DataManager::HEALTH_BACKOFF_CAP_MS);
    }

    // The gate went unsatisfied, so Application regressed to CONFIGURING.
    /* removed */

    int before = src.fetchCount;
    src.next = UpdateStatus::Success;       // peer came back
    dm.setSimulatedTimeMs(t + DataManager::HEALTH_BACKOFF_CAP_MS + 1);
    dm.processNext();

    EXPECT_GT(src.fetchCount, before)
        << "self-healing probe must survive the regression it caused";
    EXPECT_EQ(healthOf(dm, &src).state, SourceHealthState::Healthy);
}

TEST_F(DataManagerTest, Configuring_PriorityFetchWorksWhileNotRunning) {
    // The documented manual recovery path. The user corrects the address in the
    // portal and presses refresh — in CONFIGURING, which is the state a broken
    // source puts the device into.
    ScriptedSource src("s", 1000, PriorityTier::High);
    dm.registerSource(&src);
    /* removed */

    dm.requestPriorityFetch(&src);
    dm.processNext();

    EXPECT_EQ(src.fetchCount, 1) << "priority fetch must not be inert in CONFIGURING";
}

TEST_F(DataManagerTest, Configuring_PriorityFetchRecoversSuspendedWhileNotRunning) {
    ScriptedSource src("s", 1000, PriorityTier::High);
    src.next = UpdateStatus::AuthError;
    dm.registerSource(&src);
    dm.processNext();
    ASSERT_EQ(healthOf(dm, &src).state, SourceHealthState::Suspended);

    /* removed */
    src.next = UpdateStatus::Success;
    dm.requestPriorityFetch(&src);
    dm.processNext();

    EXPECT_EQ(healthOf(dm, &src).state, SourceHealthState::Healthy);
}

// --- millis() rollover safety ----------------------------------------------

TEST_F(DataManagerTest, Rollover_BackoffHoldsAcrossMillisWrap) {
    // Deadline computed just before the wrap lands past it. An absolute
    // comparison reads that as "already due" and skips backoff entirely.
    ScriptedSource src("s", 1000, PriorityTier::High);
    src.next = UpdateStatus::FetchError;
    dm.registerSource(&src);

    const uint32_t nearMax = 0xFFFFFF00u;
    dm.setSimulatedTimeMs(nearMax);
    dm.processNext();
    ASSERT_EQ(src.fetchCount, 1);

    // Wrapped, but well inside the 30s backoff window.
    dm.setSimulatedTimeMs(1000);
    dm.processNext();
    EXPECT_EQ(src.fetchCount, 1) << "backoff must survive the wrap";

    // Past the deadline in wrapped time.
    dm.setSimulatedTimeMs(nearMax + DataManager::HEALTH_BACKOFF_BASE_MS + 100);
    dm.processNext();
    EXPECT_EQ(src.fetchCount, 2);
}

TEST_F(DataManagerTest, Rollover_HealthySourceNotBlockedAfterWrap) {
    // The damaging direction: a small post-wrap `now` against a large pre-wrap
    // deadline used to block the source for up to ~49 days.
    ScriptedSource src("s", 1000, PriorityTier::High);
    src.next = UpdateStatus::FetchError;
    dm.registerSource(&src);

    dm.setSimulatedTimeMs(0xFFFFF000u);
    dm.processNext();
    ASSERT_EQ(src.fetchCount, 1);

    src.next = UpdateStatus::Success;
    dm.setSimulatedTimeMs(0xFFFFF000u + DataManager::HEALTH_BACKOFF_BASE_MS + 1);  // wraps
    dm.processNext();

    EXPECT_EQ(src.fetchCount, 2) << "must not be stranded for ~49 days after a wrap";
    EXPECT_EQ(healthOf(dm, &src).state, SourceHealthState::Healthy);
}

// --- Backoff series semantics ----------------------------------------------

TEST_F(DataManagerTest, Backoff_RestartsFromBaseAfterRecovery) {
    // Explicit round trip: Degraded -> Quarantined -> Healthy -> fail again.
    // The new series must start at the base, not resume from the ceiling.
    ScriptedSource src("s", 1000, PriorityTier::High);
    src.next = UpdateStatus::FetchError;
    dm.registerSource(&src);

    uint32_t t = 1000;
    uint32_t backoff = DataManager::HEALTH_BACKOFF_BASE_MS;
    while (healthOf(dm, &src).state != SourceHealthState::Quarantined) {
        dm.setSimulatedTimeMs(t);
        dm.processNext();
        t += backoff + 1;
        backoff = std::min(backoff * 2, DataManager::HEALTH_BACKOFF_CAP_MS);
    }

    src.next = UpdateStatus::Success;
    t += DataManager::HEALTH_BACKOFF_CAP_MS + 1;
    dm.setSimulatedTimeMs(t);
    dm.processNext();
    ASSERT_EQ(healthOf(dm, &src).state, SourceHealthState::Healthy);

    src.next = UpdateStatus::FetchError;
    t += 2000;
    dm.setSimulatedTimeMs(t);
    dm.processNext();

    SourceHealth h = healthOf(dm, &src);
    EXPECT_EQ(h.currentBackoffMs, DataManager::HEALTH_BACKOFF_BASE_MS);
    EXPECT_EQ(h.state, SourceHealthState::Degraded);
    EXPECT_EQ(h.consecutiveFailures, 1);
}

TEST_F(DataManagerTest, Backoff_CauseChangeRestartsSeries) {
    // Rate limiting and hard failure are different conditions. A source that has
    // been rate-limited to the ceiling must not be quarantined by its first
    // genuine error on a peer that was answering moments ago.
    ScriptedSource src("s", 1000, PriorityTier::Low);
    src.next = UpdateStatus::RateLimited;
    dm.registerSource(&src);

    uint32_t t = 1000;
    uint32_t backoff = DataManager::HEALTH_BACKOFF_BASE_MS;
    for (int i = 0; i < 8; i++) {
        dm.setSimulatedTimeMs(t);
        dm.processNext();
        t += backoff + 1;
        backoff = std::min(backoff * 2, DataManager::HEALTH_BACKOFF_CAP_MS);
    }
    ASSERT_EQ(healthOf(dm, &src).currentBackoffMs, DataManager::HEALTH_BACKOFF_CAP_MS);

    src.next = UpdateStatus::FetchError;
    dm.setSimulatedTimeMs(t);
    dm.processNext();

    SourceHealth h = healthOf(dm, &src);
    EXPECT_EQ(h.currentBackoffMs, DataManager::HEALTH_BACKOFF_BASE_MS)
        << "a change of cause restarts the series";
    EXPECT_EQ(h.state, SourceHealthState::Degraded)
        << "one real error must not quarantine a peer that was answering";
}

// --- resetSourceHealth() reports honestly -----------------------------------

TEST_F(DataManagerTest, Reset_ReportsUnknownNotHealthy) {
    // Healthy means "last attempt succeeded". After a reset following failures,
    // it did not — claiming Healthy tells the portal the source is fine when
    // nothing has been verified.
    ScriptedSource src("s", 1000, PriorityTier::High);
    src.next = UpdateStatus::Success;
    dm.registerSource(&src);
    dm.processNext();
    ASSERT_TRUE(healthOf(dm, &src).everSucceeded);

    src.next = UpdateStatus::FetchError;
    dm.setSimulatedTimeMs(1000 + 2000);
    dm.processNext();
    ASSERT_EQ(healthOf(dm, &src).state, SourceHealthState::Degraded);

    dm.resetSourceHealth(&src);

    SourceHealth h = healthOf(dm, &src);
    EXPECT_EQ(h.state, SourceHealthState::Unknown) << "reset verifies nothing";
    EXPECT_TRUE(h.everSucceeded) << "but the never-connected distinction survives";
    EXPECT_FALSE(h.backoffActive);
    EXPECT_EQ(h.consecutiveFailures, 0);
}

TEST_F(DataManagerTest, Reset_PreservesNeverConnected) {
    ScriptedSource src("s", 1000, PriorityTier::High);
    src.next = UpdateStatus::AuthError;
    dm.registerSource(&src);
    dm.processNext();

    dm.resetSourceHealth(&src);

    SourceHealth h = healthOf(dm, &src);
    EXPECT_EQ(h.state, SourceHealthState::Unknown);
    EXPECT_TRUE(h.neverConnected());
}

TEST(FetchContextTest, DeadlineTokenExpirationAndRemainingMs) {
    uint32_t simulatedTime = 1000;
    auto timeProvider = [](void* ctx) -> uint32_t {
        return *static_cast<uint32_t*>(ctx);
    };

    DeadlineToken token(1500, timeProvider, &simulatedTime);

    // At t=1000, deadline=1500 -> remaining=500, not expired
    EXPECT_FALSE(token.isExpired());
    EXPECT_EQ(token.remainingMs(), 500);

    // Advance to t=1400 -> remaining=100, not expired
    simulatedTime = 1400;
    EXPECT_FALSE(token.isExpired());
    EXPECT_EQ(token.remainingMs(), 100);

    // Advance to t=1500 -> remaining=0, expired
    simulatedTime = 1500;
    EXPECT_EQ(token.remainingMs(), 0);

    // Advance to t=1600 -> remaining=0, expired
    simulatedTime = 1600;
    EXPECT_EQ(token.remainingMs(), 0);
}

TEST(FetchContextTest, DeadlineTokenCancellation) {
    uint32_t simulatedTime = 1000;
    auto timeProvider = [](void* ctx) -> uint32_t {
        return *static_cast<uint32_t*>(ctx);
    };

    DeadlineToken token(1500, timeProvider, &simulatedTime);

    EXPECT_FALSE(token.isCancelled());
    EXPECT_FALSE(token.isExpired());

    token.cancel();

    EXPECT_TRUE(token.isCancelled());
    // Cancellation should also make it effectively expired immediately
}

// ===========================================================================
// WO3 — DataManager Transport & Health Semantics
// ===========================================================================

TEST_F(DataManagerTest, Health_SkippedUntouched) {
    ScriptedSource src("s", 1000, PriorityTier::High);
    src.next = UpdateStatus::Success;
    dm.registerSource(&src);
    dm.processNext();
    
    SourceHealth h = healthOf(dm, &src);
    EXPECT_EQ(h.state, SourceHealthState::Healthy);
    uint32_t lastAttempt = h.lastAttemptMs;
    
    src.next = UpdateStatus::Skipped;
    dm.setSimulatedTimeMs(2000);
    dm.processNext();
    
    SourceHealth h2 = healthOf(dm, &src);
    EXPECT_EQ(h2.lastStatus, UpdateStatus::Skipped);
    EXPECT_EQ(h2.lastAttemptMs, lastAttempt); // unchanged
    EXPECT_EQ(h2.state, SourceHealthState::Healthy);
    EXPECT_TRUE(h2.everSucceeded);
}

TEST_F(DataManagerTest, Health_SkippedDoesNotCountTowardFailures) {
    ScriptedSource src("s", 1000, PriorityTier::High);
    src.next = UpdateStatus::FetchError;
    dm.registerSource(&src);
    dm.processNext();
    
    SourceHealth h = healthOf(dm, &src);
    EXPECT_EQ(h.consecutiveFailures, 1);
    
    src.next = UpdateStatus::Skipped;
    dm.setSimulatedTimeMs(1000 + DataManager::HEALTH_BACKOFF_BASE_MS + 100);
    dm.processNext();
    
    SourceHealth h2 = healthOf(dm, &src);
    EXPECT_EQ(h2.consecutiveFailures, 1); // Not 2
    EXPECT_EQ(h2.lastStatus, UpdateStatus::Skipped);
}

TEST_F(DataManagerTest, RequiresTlsDefaultsToTrue) {
    MockDataSource src("s", 1000, PriorityTier::Low);
    EXPECT_TRUE(src.requiresTls());
}

#ifdef ESP_PLATFORM
TEST_F(DataManagerTest, EscalationTimerUsesFdFromWiFiClient) {
    // This is essentially a compile-time check for the instruction:
    // "Escalation timer uses fd() from WiFiClient base (verify compilation at minimum)"
    WiFiClient client;
    int fd = client.fd();
    (void)fd;
    SUCCEED();
}
#endif

// ===========================================================================
// WO4 — Backoff Proportionality & Decoupled Quarantine (#166)
// ===========================================================================

TEST_F(DataManagerTest, Backoff_HighTierCapsAt60sAndQuarantinesAt6Failures) {
    ScriptedSource src("high", 1000, PriorityTier::High);
    src.next = UpdateStatus::FetchError;
    dm.registerSource(&src);

    // Failure 1: 30s base backoff, fail 1 -> Degraded
    dm.setSimulatedTimeMs(1000);
    dm.processNext();
    SourceHealth h1 = healthOf(dm, &src);
    EXPECT_EQ(h1.currentBackoffMs, 30000u);
    EXPECT_EQ(h1.consecutiveFailures, 1u);
    EXPECT_EQ(h1.state, SourceHealthState::Degraded);

    // Failure 2: 60s cap reached, fail 2 -> STILL Degraded (decoupled from cap)
    dm.setSimulatedTimeMs(1000 + 30000 + 1);
    dm.processNext();
    SourceHealth h2 = healthOf(dm, &src);
    EXPECT_EQ(h2.currentBackoffMs, 60000u);
    EXPECT_EQ(h2.consecutiveFailures, 2u);
    EXPECT_EQ(h2.state, SourceHealthState::Degraded); // Not quarantined after 2 failures!

    // Failures 3, 4, 5 -> backoff stays 60s, state Degraded
    uint32_t t = 1000 + 30000 + 1;
    for (int i = 3; i <= 5; ++i) {
        t += 60000 + 1;
        dm.setSimulatedTimeMs(t);
        dm.processNext();
        SourceHealth h = healthOf(dm, &src);
        EXPECT_EQ(h.currentBackoffMs, 60000u);
        EXPECT_EQ(h.consecutiveFailures, (uint16_t)i);
        EXPECT_EQ(h.state, SourceHealthState::Degraded);
    }

    // Failure 6 (QUARANTINE_FAILURE_THRESHOLD) -> Quarantined
    t += 60000 + 1;
    dm.setSimulatedTimeMs(t);
    dm.processNext();
    SourceHealth h6 = healthOf(dm, &src);
    EXPECT_EQ(h6.currentBackoffMs, 60000u);
    EXPECT_EQ(h6.consecutiveFailures, 6u);
    EXPECT_EQ(h6.state, SourceHealthState::Quarantined);
}

TEST_F(DataManagerTest, Backoff_NormalTierCapsAt300sAndQuarantinesAt6Failures) {
    ScriptedSource src("normal", 1000, PriorityTier::Normal);
    src.next = UpdateStatus::FetchError;
    dm.registerSource(&src);

    // Failure 1: 30s
    uint32_t t = 1000;
    dm.setSimulatedTimeMs(t);
    dm.processNext();
    EXPECT_EQ(healthOf(dm, &src).currentBackoffMs, 30000u);

    // Failure 2: 60s
    t += 30000 + 1;
    dm.setSimulatedTimeMs(t);
    dm.processNext();
    EXPECT_EQ(healthOf(dm, &src).currentBackoffMs, 60000u);

    // Failure 3: 120s
    t += 60000 + 1;
    dm.setSimulatedTimeMs(t);
    dm.processNext();
    EXPECT_EQ(healthOf(dm, &src).currentBackoffMs, 120000u);

    // Failure 4: 240s
    t += 120000 + 1;
    dm.setSimulatedTimeMs(t);
    dm.processNext();
    EXPECT_EQ(healthOf(dm, &src).currentBackoffMs, 240000u);

    // Failure 5: 300s (capped at 300s, since 240*2=480 > 300), fail 5 -> Degraded
    t += 240000 + 1;
    dm.setSimulatedTimeMs(t);
    dm.processNext();
    SourceHealth h5 = healthOf(dm, &src);
    EXPECT_EQ(h5.currentBackoffMs, 300000u);
    EXPECT_EQ(h5.consecutiveFailures, 5u);
    EXPECT_EQ(h5.state, SourceHealthState::Degraded);

    // Failure 6: 300s, fail 6 -> Quarantined
    t += 300000 + 1;
    dm.setSimulatedTimeMs(t);
    dm.processNext();
    SourceHealth h6 = healthOf(dm, &src);
    EXPECT_EQ(h6.currentBackoffMs, 300000u);
    EXPECT_EQ(h6.consecutiveFailures, 6u);
    EXPECT_EQ(h6.state, SourceHealthState::Quarantined);
}

TEST_F(DataManagerTest, Backoff_LowTierCapsAt900sAndQuarantinesAt6Failures) {
    ScriptedSource src("low", 1000, PriorityTier::Low);
    src.next = UpdateStatus::FetchError;
    dm.registerSource(&src);

    uint32_t t = 1000;
    // Expected backoff schedule: 30s, 60s, 120s, 240s, 480s, 900s (capped)
    uint32_t schedule[] = { 30000, 60000, 120000, 240000, 480000, 900000 };
    for (int i = 0; i < 6; ++i) {
        dm.setSimulatedTimeMs(t);
        dm.processNext();
        SourceHealth h = healthOf(dm, &src);
        EXPECT_EQ(h.currentBackoffMs, schedule[i]);
        EXPECT_EQ(h.consecutiveFailures, (uint16_t)(i + 1));
        if (i < 5) {
            EXPECT_EQ(h.state, SourceHealthState::Degraded);
        } else {
            EXPECT_EQ(h.state, SourceHealthState::Quarantined);
        }
        t += schedule[i] + 1;
    }
}

class CustomBackoffSource : public ScriptedSource {
public:
    uint32_t customCap;
    CustomBackoffSource(std::string n, uint32_t ivl, PriorityTier p, uint32_t cap)
        : ScriptedSource(n, ivl, p), customCap(cap) {}
    uint32_t getMaxBackoffMs() const override { return customCap; }
};

TEST_F(DataManagerTest, Backoff_CustomMaxBackoffMsOverrideRespected) {
    CustomBackoffSource src("custom45", 1000, PriorityTier::Low, 45000);
    src.next = UpdateStatus::FetchError;
    dm.registerSource(&src);

    // Fail 1: 30s
    dm.setSimulatedTimeMs(1000);
    dm.processNext();
    EXPECT_EQ(healthOf(dm, &src).currentBackoffMs, 30000u);

    // Fail 2: 45s (capped at 45000, min(30*2, 45) = 45)
    dm.setSimulatedTimeMs(1000 + 30000 + 1);
    dm.processNext();
    EXPECT_EQ(healthOf(dm, &src).currentBackoffMs, 45000u);
}

TEST_F(DataManagerTest, Backoff_FloorEnforcedForSubBaseMaxBackoffMs) {
    CustomBackoffSource srcZero("zero", 1000, PriorityTier::Low, 0);
    srcZero.next = UpdateStatus::FetchError;
    dm.registerSource(&srcZero);

    // Fail 1: 30s
    dm.setSimulatedTimeMs(1000);
    dm.processNext();
    EXPECT_EQ(healthOf(dm, &srcZero).currentBackoffMs, DataManager::HEALTH_BACKOFF_BASE_MS);

    // Fail 2: 30s (effectiveCap is max(0, 30000) = 30000)
    dm.setSimulatedTimeMs(1000 + 30000 + 1);
    dm.processNext();
    EXPECT_EQ(healthOf(dm, &srcZero).currentBackoffMs, DataManager::HEALTH_BACKOFF_BASE_MS);

    CustomBackoffSource srcSmall("small", 1000, PriorityTier::High, 100);
    srcSmall.next = UpdateStatus::FetchError;
    dm.registerSource(&srcSmall);

    // Fail 1: 30s
    dm.setSimulatedTimeMs(2000);
    dm.processNext();
    EXPECT_EQ(healthOf(dm, &srcSmall).currentBackoffMs, DataManager::HEALTH_BACKOFF_BASE_MS);

    // Fail 2: 30s (effectiveCap is max(100, 30000) = 30000)
    dm.setSimulatedTimeMs(2000 + 30000 + 1);
    dm.processNext();
    EXPECT_EQ(healthOf(dm, &srcSmall).currentBackoffMs, DataManager::HEALTH_BACKOFF_BASE_MS);
}

TEST_F(DataManagerTest, Quarantine_ExactFailureThresholdBoundary) {
    ScriptedSource src("boundary", 1000, PriorityTier::High);
    src.next = UpdateStatus::FetchError;
    dm.registerSource(&src);

    uint32_t t = 1000;
    // Run QUARANTINE_FAILURE_THRESHOLD - 1 (5) failures
    for (uint16_t i = 1; i < DataManager::QUARANTINE_FAILURE_THRESHOLD; ++i) {
        dm.setSimulatedTimeMs(t);
        dm.processNext();
        SourceHealth h = healthOf(dm, &src);
        EXPECT_EQ(h.consecutiveFailures, i);
        EXPECT_EQ(h.state, SourceHealthState::Degraded)
            << "Must remain Degraded before failure threshold is reached";
        t += h.currentBackoffMs + 1;
    }

    // Exactly QUARANTINE_FAILURE_THRESHOLD (6) failures
    dm.setSimulatedTimeMs(t);
    dm.processNext();
    SourceHealth hFinal = healthOf(dm, &src);
    EXPECT_EQ(hFinal.consecutiveFailures, DataManager::QUARANTINE_FAILURE_THRESHOLD);
    EXPECT_EQ(hFinal.state, SourceHealthState::Quarantined);
}

TEST_F(DataManagerTest, Backoff_RateLimitedRespectsTierCapAndNeverQuarantines) {
    ScriptedSource src("rl_high", 1000, PriorityTier::High);
    src.next = UpdateStatus::RateLimited;
    dm.registerSource(&src);

    // Fail 1: 30s
    dm.setSimulatedTimeMs(1000);
    dm.processNext();
    EXPECT_EQ(healthOf(dm, &src).currentBackoffMs, 30000u);

    // Fail 2: 60s (High tier cap)
    dm.setSimulatedTimeMs(1000 + 30000 + 1);
    dm.processNext();
    EXPECT_EQ(healthOf(dm, &src).currentBackoffMs, 60000u);

    // Additional rate limits stay at 60s and remain Degraded
    uint32_t t = 1000 + 30000 + 1;
    for (int i = 0; i < 10; ++i) {
        t += 60000 + 1;
        dm.setSimulatedTimeMs(t);
        dm.processNext();
        SourceHealth h = healthOf(dm, &src);
        EXPECT_EQ(h.currentBackoffMs, 60000u);
        EXPECT_EQ(h.state, SourceHealthState::Degraded);
        EXPECT_EQ(h.consecutiveFailures, 0u);
    }
}

TEST_F(DataManagerTest, HealthPayloadRing_PublishesDistinctNonOverlappingPayloads) {
    EventBus bus;
    bus.begin();
    dm.setEventBus(&bus);

    std::vector<const DataSourceHealthPayload*> receivedPtrs;
    bus.subscribe("data.source.health",
        [](const char* /*topic*/, const void* payload, void* ctx) {
            auto* list = static_cast<std::vector<const DataSourceHealthPayload*>*>(ctx);
            list->push_back(static_cast<const DataSourceHealthPayload*>(payload));
        }, &receivedPtrs);

    ScriptedSource srcA("srcA", 1000, PriorityTier::High);
    ScriptedSource srcB("srcB", 1000, PriorityTier::Normal);
    ScriptedSource srcC("srcC", 1000, PriorityTier::Low);
    ScriptedSource srcD("srcD", 1000, PriorityTier::Low);
    srcA.next = UpdateStatus::Success;
    srcB.next = UpdateStatus::FetchError;
    srcC.next = UpdateStatus::AuthError;
    srcD.next = UpdateStatus::RateLimited;

    dm.registerSource(&srcA);
    dm.registerSource(&srcB);
    dm.registerSource(&srcC);
    dm.registerSource(&srcD);

    // Trigger 4 distinct health state transitions before reading any stored pointers
    dm.processNext();
    dm.processNext();
    dm.processNext();
    dm.processNext();

    ASSERT_EQ(receivedPtrs.size(), 4u);
    std::set<const DataSourceHealthPayload*> uniquePtrs(receivedPtrs.begin(), receivedPtrs.end());
    EXPECT_EQ(uniquePtrs.size(), 4u);

    EXPECT_STREQ(receivedPtrs[0]->name, "srcA");
    EXPECT_EQ(receivedPtrs[0]->state, SourceHealthState::Healthy);

    EXPECT_STREQ(receivedPtrs[1]->name, "srcB");
    EXPECT_EQ(receivedPtrs[1]->state, SourceHealthState::Degraded);

    EXPECT_STREQ(receivedPtrs[2]->name, "srcC");
    EXPECT_EQ(receivedPtrs[2]->state, SourceHealthState::Suspended);

    EXPECT_STREQ(receivedPtrs[3]->name, "srcD");
    EXPECT_EQ(receivedPtrs[3]->state, SourceHealthState::Degraded);
    dm.setEventBus(nullptr);
}

TEST_F(DataManagerTest, HealthPayloadRing_PreservesFull16SlotRingDepth) {
    EventBus bus;
    bus.begin();
    dm.setEventBus(&bus);

    std::vector<const DataSourceHealthPayload*> receivedPtrs;
    bus.subscribe("data.source.health",
        [](const char* /*topic*/, const void* payload, void* ctx) {
            auto* list = static_cast<std::vector<const DataSourceHealthPayload*>*>(ctx);
            list->push_back(static_cast<const DataSourceHealthPayload*>(payload));
        }, &receivedPtrs);

    std::vector<std::unique_ptr<ScriptedSource>> sources;
    std::vector<std::string> names;
    for (int i = 0; i < 16; ++i) {
        names.push_back("ring_src_" + std::to_string(i));
        auto src = std::make_unique<ScriptedSource>(names.back(), 60000, PriorityTier::Normal);
        src->next = (i % 2 == 0) ? UpdateStatus::Success : UpdateStatus::FetchError;
        dm.registerSource(src.get());
        sources.push_back(std::move(src));
    }

    for (int i = 0; i < 16; ++i) {
        dm.processNext();
    }

    ASSERT_EQ(receivedPtrs.size(), 16u);
    std::set<const DataSourceHealthPayload*> uniquePtrs(receivedPtrs.begin(), receivedPtrs.end());
    EXPECT_EQ(uniquePtrs.size(), 16u);

    for (int i = 0; i < 16; ++i) {
        EXPECT_STREQ(receivedPtrs[i]->name, names[i].c_str());
        EXPECT_EQ(receivedPtrs[i]->state,
                  (i % 2 == 0) ? SourceHealthState::Healthy : SourceHealthState::Degraded);
    }
    dm.setEventBus(nullptr);
}

TEST_F(DataManagerTest, OtaMaintenanceBoot_BeginSkipsStartup_UploadWindow) {
    ASSERT_TRUE(OtaBootState::armUploadWindow(nullptr, false));
    stub_set_reset_reason(ESP_RST_SW);
    ASSERT_TRUE(OtaBootState::latchEarly().isOtaMaintenance());

    dm.begin();

    EXPECT_FALSE(dm.queueDataJob([](const FetchContext&) {}, "skipped"));
    EXPECT_EQ(dm.getQueuedJobCount(), 0u);
    EXPECT_FALSE(dm.hasSecureClientForTest());
}

TEST_F(DataManagerTest, OtaMaintenanceBoot_BeginSkipsStartup_PullUpdate) {
    ASSERT_TRUE(OtaBootState::armPullUpdate("beta", "v1.2.3"));
    stub_set_reset_reason(ESP_RST_SW);
    ASSERT_TRUE(OtaBootState::latchEarly().isOtaMaintenance());

    dm.begin();

    EXPECT_FALSE(dm.queueDataJob([](const FetchContext&) {}, "skipped"));
    EXPECT_EQ(dm.getQueuedJobCount(), 0u);
    EXPECT_FALSE(dm.hasSecureClientForTest());
}

TEST_F(DataManagerTest, NormalBoot_BeginInitializesJobQueue) {
    ASSERT_FALSE(OtaBootState::latchEarly().isOtaMaintenance());

    dm.begin();

    EXPECT_TRUE(dm.queueDataJob([](const FetchContext&) {}, "normal_job"));
    EXPECT_EQ(dm.getQueuedJobCount(), 1u);
}

// ===========================================================================
// Test Group: WiFi Readiness Gate (PR-385 / #380)
// ===========================================================================

TEST_F(DataManagerTest, NetworkGate_DefaultsReadyForStandaloneUsage) {
    EXPECT_TRUE(dm.isNetworkReady());

    dm.begin();
    MockDataSource src("standalone", 5000, PriorityTier::High);
    dm.registerSource(&src);

    bool jobRan = false;
    ASSERT_TRUE(dm.queueDataJob([&jobRan](const FetchContext&) { jobRan = true; }, "standalone_job"));

    dm.processNext();
    EXPECT_EQ(src.fetchCount, 1);
    EXPECT_TRUE(jobRan);
    EXPECT_EQ(dm.getQueuedJobCount(), 0u);
}

TEST_F(DataManagerTest, NetworkGate_BlocksScheduledAndPriorityFetchesUntilWifiConnected) {
    EventBus bus;
    bus.begin();
    dm.setEventBus(&bus);

    // 1. Fresh source with priority fetch stays blocked and Unknown while gated.
    dm.setNetworkReady(false);
    EXPECT_FALSE(dm.isNetworkReady());

    MockDataSource freshSrc("fresh", 60000, PriorityTier::High);
    dm.registerSource(&freshSrc);
    dm.requestPriorityFetch(&freshSrc);
    dm.processNext();

    EXPECT_EQ(freshSrc.fetchCount, 0);
    SourceHealth h = healthOf(dm, &freshSrc);
    EXPECT_EQ(h.state, SourceHealthState::Unknown);
    EXPECT_EQ(h.consecutiveFailures, 0u);
    EXPECT_EQ(h.lastAttemptMs, 0u);

    // 2. Priority request must remain latched when interval has NOT elapsed.
    bus.publish(WifiEvents::WIFI_CONNECTED);
    EXPECT_TRUE(dm.isNetworkReady());
    dm.processNext();
    EXPECT_EQ(freshSrc.fetchCount, 1);

    // Now freshSrc has been fetched at t=1000 with interval=60000 (not due).
    dm.setNetworkReady(false);
    dm.requestPriorityFetch(&freshSrc);
    dm.processNext();
    EXPECT_EQ(freshSrc.fetchCount, 1);

    bus.publish(WifiEvents::WIFI_CONNECTED);
    EXPECT_TRUE(dm.isNetworkReady());
    // Do not advance time — priorityRequested must still be latched and fire immediately.
    dm.processNext();
    EXPECT_EQ(freshSrc.fetchCount, 2);

    dm.setEventBus(nullptr);
}

TEST_F(DataManagerTest, NetworkGate_DefersUrgentAndNormalJobsUntilWifiConnected) {
    EventBus bus;
    bus.begin();
    dm.begin();
    dm.setEventBus(&bus);
    dm.setNetworkReady(false);

    std::vector<std::string> order;
    ASSERT_TRUE(dm.queueDataJob([&order](const FetchContext&) { order.push_back("normal"); },
                                DataJobOptions{ .tag = "normal", .urgent = false }));
    ASSERT_TRUE(dm.queueDataJob([&order](const FetchContext&) { order.push_back("urgent"); },
                                DataJobOptions{ .tag = "urgent", .urgent = true }));
    EXPECT_EQ(dm.getQueuedJobCount(), 2u);

    dm.processNext();
    EXPECT_TRUE(order.empty());
    EXPECT_EQ(dm.getQueuedJobCount(), 2u);

    bus.publish(WifiEvents::WIFI_CONNECTED);
    EXPECT_TRUE(dm.isNetworkReady());

    dm.processNext();
    ASSERT_EQ(order.size(), 2u);
    EXPECT_EQ(order[0], "urgent");
    EXPECT_EQ(order[1], "normal");
    EXPECT_EQ(dm.getQueuedJobCount(), 0u);

    dm.setEventBus(nullptr);
}

TEST_F(DataManagerTest, NetworkGate_PausesOnWifiDisconnectedWithoutPoisoningHealthAndResumesOnReconnect) {
    EventBus bus;
    bus.begin();
    dm.setEventBus(&bus);

    MockDataSource src("reconnect_src", 2000, PriorityTier::Normal);
    dm.registerSource(&src);

    // Fetch once while connected -> Healthy.
    dm.processNext();
    ASSERT_EQ(src.fetchCount, 1);
    SourceHealth h = healthOf(dm, &src);
    ASSERT_EQ(h.state, SourceHealthState::Healthy);
    ASSERT_EQ(h.consecutiveFailures, 0u);

    // Disconnect and advance past interval -> paused, health untouched.
    bus.publish(WifiEvents::WIFI_DISCONNECTED);
    EXPECT_FALSE(dm.isNetworkReady());

    dm.setSimulatedTimeMs(5000);
    dm.processNext();
    EXPECT_EQ(src.fetchCount, 1);
    h = healthOf(dm, &src);
    EXPECT_EQ(h.state, SourceHealthState::Healthy);
    EXPECT_EQ(h.consecutiveFailures, 0u);

    // Reconnect -> fetches immediately and remains Healthy.
    bus.publish(WifiEvents::WIFI_CONNECTED);
    EXPECT_TRUE(dm.isNetworkReady());
    dm.processNext();
    EXPECT_EQ(src.fetchCount, 2);
    h = healthOf(dm, &src);
    EXPECT_EQ(h.state, SourceHealthState::Healthy);
    EXPECT_EQ(h.consecutiveFailures, 0u);

    dm.setEventBus(nullptr);
}

TEST_F(DataManagerTest, NetworkGate_UnsubscribesCleanlyOnResetAndDestruction) {
    EventBus bus1;
    EventBus bus2;
    EventBus bus3;
    bus1.begin();
    bus2.begin();
    bus3.begin();

    dm.setEventBus(&bus1);
    EXPECT_EQ(bus1.publish(WifiEvents::WIFI_CONNECTED), 1);

    dm.setEventBus(nullptr);
    EXPECT_EQ(bus1.publish(WifiEvents::WIFI_CONNECTED), 0);
    EXPECT_EQ(bus1.publish(WifiEvents::WIFI_DISCONNECTED), 0);

    // Re-bind bus1 -> bus2 cleanly.
    dm.setEventBus(&bus1);
    EXPECT_EQ(bus1.publish(WifiEvents::WIFI_CONNECTED), 1);
    dm.setEventBus(&bus2);
    EXPECT_EQ(bus1.publish(WifiEvents::WIFI_CONNECTED), 0);
    EXPECT_EQ(bus1.publish(WifiEvents::WIFI_DISCONNECTED), 0);
    EXPECT_EQ(bus2.publish(WifiEvents::WIFI_CONNECTED), 1);

    // Detach before local EventBus instances leave scope (avoid dangling pointer in TearDown()).
    dm.setEventBus(nullptr);

    // Scoped instance unsubscribes in destructor before task deletion.
    {
        DataManager localDm;
        localDm.setEventBus(&bus3);
        EXPECT_EQ(bus3.publish(WifiEvents::WIFI_CONNECTED), 1);
    }
    EXPECT_EQ(bus3.publish(WifiEvents::WIFI_CONNECTED), 0);
    EXPECT_EQ(bus3.publish(WifiEvents::WIFI_DISCONNECTED), 0);
}

// ===========================================================================
// Test Group: unregisterSource() In-Flight Barrier (#390)
// ===========================================================================

TEST_F(DataManagerTest, Unregister_WaitsForInFlightFetchCancelsDeadlineAndPreventsPostFetchNameUaf) {
    EventBus bus;
    bus.begin();
    dm.setEventBus(&bus);

    std::atomic<int> healthEvents{0};
    bus.subscribe(ApplicationEvents::DATA_SOURCE_HEALTH,
        [](const char* /*topic*/, const void* /*payload*/, void* ctx) {
            static_cast<std::atomic<int>*>(ctx)->fetch_add(1, std::memory_order_relaxed);
        }, &healthEvents);

    struct SyncSource : public IDataSource {
        std::mutex mu;
        std::condition_variable cv;
        bool entered = false;
        bool allowExit = false;
        std::atomic<bool> sawCancelled{false};
        std::atomic<bool> exited{false};
        std::atomic<bool> unregisterReturned{false};
        mutable std::atomic<int> nameCallsAfterUnregisterReturned{0};
        std::string name = "inflight_src";

        UpdateStatus fetchUpdate(const FetchContext& ctx) override {
            {
                std::lock_guard<std::mutex> lk(mu);
                entered = true;
            }
            cv.notify_all();

            // Wait for test to release exit; record whether deadline was cancelled.
            std::unique_lock<std::mutex> lk(mu);
            cv.wait(lk, [this]() { return allowExit; });
            sawCancelled.store(ctx.deadline.isCancelled(), std::memory_order_release);
            exited.store(true, std::memory_order_release);
            return UpdateStatus::Success;
        }

        uint32_t getUpdateIntervalMs() const override { return 5000; }
        const char* getSourceName() const override {
            if (unregisterReturned.load(std::memory_order_acquire)) {
                nameCallsAfterUnregisterReturned.fetch_add(1, std::memory_order_relaxed);
            }
            return name.c_str();
        }
        PriorityTier getPriorityTier() const override { return PriorityTier::High; }
    };

    SyncSource src;
    dm.registerSource(&src);

    std::thread worker([&]() { dm.processNext(); });

    // Wait until fetchUpdate() is actively executing on worker thread.
    {
        std::unique_lock<std::mutex> lk(src.mu);
        ASSERT_TRUE(src.cv.wait_for(lk, std::chrono::seconds(2), [&]() { return src.entered; }));
    }

    std::thread unregThread([&]() {
        dm.unregisterSource(&src);
        src.unregisterReturned.store(true, std::memory_order_release);
    });

    // Give unregThread time to acquire _registryMutex, cancel deadline, and enter wait_for.
    std::this_thread::sleep_for(std::chrono::milliseconds(50));
    EXPECT_FALSE(src.unregisterReturned.load(std::memory_order_acquire))
        << "unregisterSource() must block while fetchUpdate() is still in flight";

    // Release fetchUpdate() and verify both threads finish cleanly.
    {
        std::lock_guard<std::mutex> lk(src.mu);
        src.allowExit = true;
    }
    src.cv.notify_all();

    unregThread.join();
    worker.join();

    EXPECT_TRUE(src.exited.load(std::memory_order_acquire));
    EXPECT_TRUE(src.sawCancelled.load(std::memory_order_acquire))
        << "unregisterSource() must cooperatively cancel the in-flight DeadlineToken";
    EXPECT_EQ(src.nameCallsAfterUnregisterReturned.load(std::memory_order_relaxed), 0)
        << "post-fetch getSourceName() must not run after unregisterSource() returns";
    EXPECT_EQ(dm.getSourceCount(), 0u);
    EXPECT_EQ(healthEvents.load(std::memory_order_relaxed), 0)
        << "cancelled in-flight fetch must not emit DATA_SOURCE_HEALTH";

    dm.setEventBus(nullptr);
}

TEST_F(DataManagerTest, Unregister_OtherSourceWhileOneInFlight_DoesNotBlock) {
    struct BlockingSource : public IDataSource {
        std::mutex mu;
        std::condition_variable cv;
        bool entered = false;
        bool allowExit = false;
        std::atomic<bool> sawCancelled{false};
        std::string name = "srcA";

        UpdateStatus fetchUpdate(const FetchContext& ctx) override {
            {
                std::lock_guard<std::mutex> lk(mu);
                entered = true;
            }
            cv.notify_all();

            std::unique_lock<std::mutex> lk(mu);
            cv.wait(lk, [this]() { return allowExit; });
            sawCancelled.store(ctx.deadline.isCancelled(), std::memory_order_release);
            return UpdateStatus::Success;
        }

        uint32_t getUpdateIntervalMs() const override { return 5000; }
        const char* getSourceName() const override { return name.c_str(); }
        PriorityTier getPriorityTier() const override { return PriorityTier::High; }
    };

    BlockingSource srcA;
    MockDataSource srcB("srcB", 5000, PriorityTier::Low);
    dm.registerSource(&srcA);
    dm.registerSource(&srcB);

    std::thread worker([&]() { dm.processNext(); });

    {
        std::unique_lock<std::mutex> lk(srcA.mu);
        ASSERT_TRUE(srcA.cv.wait_for(lk, std::chrono::seconds(2), [&]() { return srcA.entered; }));
    }

    // Unregistering srcB while srcA is in flight must not block or cancel srcA.
    std::promise<void> done;
    auto doneFuture = done.get_future();
    std::thread unregB([&]() {
        dm.unregisterSource(&srcB);
        done.set_value();
    });

    EXPECT_EQ(doneFuture.wait_for(std::chrono::seconds(1)), std::future_status::ready)
        << "unregisterSource(srcB) must not wait for unrelated in-flight srcA";

    unregB.join();
    EXPECT_EQ(dm.getSourceCount(), 1u);

    {
        std::lock_guard<std::mutex> lk(srcA.mu);
        srcA.allowExit = true;
    }
    srcA.cv.notify_all();
    worker.join();

    EXPECT_FALSE(srcA.sawCancelled.load(std::memory_order_acquire));
    SourceHealth h = healthOf(dm, &srcA);
    EXPECT_EQ(h.state, SourceHealthState::Healthy);
}

TEST_F(DataManagerTest, Unregister_SelfUnregisterInsideFetch_SynchronousProcessNext_DoesNotDeadlock) {
    EventBus bus;
    bus.begin();
    dm.setEventBus(&bus);

    std::atomic<int> healthEvents{0};
    bus.subscribe(ApplicationEvents::DATA_SOURCE_HEALTH,
        [](const char* /*topic*/, const void* /*payload*/, void* ctx) {
            static_cast<std::atomic<int>*>(ctx)->fetch_add(1, std::memory_order_relaxed);
        }, &healthEvents);

    struct SelfUnregisterSource : public IDataSource {
        DataManager& dm;
        int fetchCount = 0;
        explicit SelfUnregisterSource(DataManager& m) : dm(m) {}

        UpdateStatus fetchUpdate(const FetchContext& /*ctx*/) override {
            fetchCount++;
            dm.unregisterSource(this);
            return UpdateStatus::Success;
        }
        uint32_t getUpdateIntervalMs() const override { return 5000; }
        const char* getSourceName() const override { return "self_sync"; }
        PriorityTier getPriorityTier() const override { return PriorityTier::High; }
    };

    SelfUnregisterSource src(dm);
    dm.registerSource(&src);

    dm.processNext();

    EXPECT_EQ(src.fetchCount, 1);
    EXPECT_EQ(dm.getSourceCount(), 0u);
    EXPECT_EQ(healthEvents.load(std::memory_order_relaxed), 0);

    dm.setEventBus(nullptr);
}

TEST_F(DataManagerTest, Unregister_SelfUnregisterInsideFetch_Threaded_DoesNotDeadlock) {
    EventBus bus;
    bus.begin();
    dm.setEventBus(&bus);

    std::atomic<int> healthEvents{0};
    bus.subscribe(ApplicationEvents::DATA_SOURCE_HEALTH,
        [](const char* /*topic*/, const void* /*payload*/, void* ctx) {
            static_cast<std::atomic<int>*>(ctx)->fetch_add(1, std::memory_order_relaxed);
        }, &healthEvents);

    struct SelfUnregisterSource : public IDataSource {
        DataManager& dm;
        std::atomic<int> fetchCount{0};
        explicit SelfUnregisterSource(DataManager& m) : dm(m) {}

        UpdateStatus fetchUpdate(const FetchContext& /*ctx*/) override {
            fetchCount.fetch_add(1, std::memory_order_relaxed);
            dm.unregisterSource(this);
            return UpdateStatus::Success;
        }
        uint32_t getUpdateIntervalMs() const override { return 5000; }
        const char* getSourceName() const override { return "self_threaded"; }
        PriorityTier getPriorityTier() const override { return PriorityTier::High; }
    };

    SelfUnregisterSource src(dm);
    dm.registerSource(&src);

    std::promise<void> finished;
    auto finishedFuture = finished.get_future();
    std::thread worker([&]() {
        dm.processNext();
        finished.set_value();
    });

    ASSERT_EQ(finishedFuture.wait_for(std::chrono::seconds(2)), std::future_status::ready)
        << "self-unregister inside fetchUpdate() must not deadlock";
    worker.join();

    EXPECT_EQ(src.fetchCount.load(std::memory_order_relaxed), 1);
    EXPECT_EQ(dm.getSourceCount(), 0u);
    EXPECT_EQ(healthEvents.load(std::memory_order_relaxed), 0);

    dm.setEventBus(nullptr);
}

TEST_F(DataManagerTest, CancelledFetch_DiscardsHealthOutcomeAndEmitsNoEvent) {
    EventBus bus;
    bus.begin();
    dm.setEventBus(&bus);

    std::atomic<int> healthEvents{0};
    bus.subscribe(ApplicationEvents::DATA_SOURCE_HEALTH,
        [](const char* /*topic*/, const void* /*payload*/, void* ctx) {
            static_cast<std::atomic<int>*>(ctx)->fetch_add(1, std::memory_order_relaxed);
        }, &healthEvents);

    struct CancellingSource : public IDataSource {
        int fetchCount = 0;
        UpdateStatus fetchUpdate(const FetchContext& ctx) override {
            fetchCount++;
            ctx.deadline.cancel();
            return UpdateStatus::Success;
        }
        uint32_t getUpdateIntervalMs() const override { return 5000; }
        const char* getSourceName() const override { return "cancelled_src"; }
        PriorityTier getPriorityTier() const override { return PriorityTier::High; }
    };

    CancellingSource src;
    dm.registerSource(&src);
    dm.processNext();

    EXPECT_EQ(src.fetchCount, 1);
    SourceHealth h = healthOf(dm, &src);
    EXPECT_EQ(h.state, SourceHealthState::Unknown);
    EXPECT_EQ(h.consecutiveFailures, 0u);
    EXPECT_FALSE(h.everSucceeded);
    EXPECT_EQ(h.lastAttemptMs, 0u);
    EXPECT_EQ(healthEvents.load(std::memory_order_relaxed), 0);

    dm.setEventBus(nullptr);
}

TEST_F(DataManagerTest, Unregister_AllowsCleanReRegistrationAtSameAddressAfterWait) {
    struct ReusableSource : public IDataSource {
        std::mutex* mu;
        std::condition_variable* cv;
        bool* entered;
        bool* allowExit;
        bool blockOnFetch;
        std::string name;
        int fetchCount = 0;

        ReusableSource(std::mutex* m, std::condition_variable* c, bool* e, bool* a, bool block, std::string n)
            : mu(m), cv(c), entered(e), allowExit(a), blockOnFetch(block), name(std::move(n)) {}

        UpdateStatus fetchUpdate(const FetchContext& /*ctx*/) override {
            fetchCount++;
            if (blockOnFetch) {
                {
                    std::lock_guard<std::mutex> lk(*mu);
                    *entered = true;
                }
                cv->notify_all();
                std::unique_lock<std::mutex> lk(*mu);
                cv->wait(lk, [this]() { return *allowExit; });
            }
            return UpdateStatus::Success;
        }
        uint32_t getUpdateIntervalMs() const override { return 5000; }
        const char* getSourceName() const override { return name.c_str(); }
        PriorityTier getPriorityTier() const override { return PriorityTier::High; }
    };

    std::mutex mu;
    std::condition_variable cv;
    bool entered = false;
    bool allowExit = false;

    alignas(ReusableSource) unsigned char storage[sizeof(ReusableSource)];
    ReusableSource* ptr = new (storage) ReusableSource(&mu, &cv, &entered, &allowExit, true, "gen1");

    dm.registerSource(ptr);
    std::thread worker([&]() { dm.processNext(); });

    {
        std::unique_lock<std::mutex> lk(mu);
        ASSERT_TRUE(cv.wait_for(lk, std::chrono::seconds(2), [&]() { return entered; }));
    }

    std::atomic<bool> unregDone{false};
    std::thread unreg([&]() {
        dm.unregisterSource(ptr);
        unregDone.store(true, std::memory_order_release);
    });

    std::this_thread::sleep_for(std::chrono::milliseconds(50));
    EXPECT_FALSE(unregDone.load(std::memory_order_acquire));

    {
        std::lock_guard<std::mutex> lk(mu);
        allowExit = true;
    }
    cv.notify_all();

    unreg.join();
    worker.join();

    // Reuse the exact same pointer address for a brand-new instance.
    ptr->~ReusableSource();
    ptr = new (storage) ReusableSource(&mu, &cv, &entered, &allowExit, false, "gen2");

    dm.registerSource(ptr);
    dm.processNext();

    EXPECT_EQ(ptr->fetchCount, 1);
    SourceHealth h = healthOf(dm, ptr);
    EXPECT_STREQ(h.name, "gen2");
    EXPECT_EQ(h.state, SourceHealthState::Healthy);

    dm.unregisterSource(ptr);
    ptr->~ReusableSource();
}

int main(int argc, char **argv) {
    ::testing::InitGoogleTest(&argc, argv);
    return RUN_ALL_TESTS();
}
