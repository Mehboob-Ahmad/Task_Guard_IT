#include "modules/TaskScheduler.h"

#include <atomic>
#include <chrono>
#include <iostream>
#include <string>
#include <thread>

void tgAssert(bool condition, const std::string& message, const char* file, int line);
#define TG_ASSERT(cond, msg) tgAssert((cond), (msg), __FILE__, __LINE__)

void runSchedulerTests() {
    std::cout << "  [Test] TaskScheduler (TG-03)...\n";
    taskguard::TaskScheduler scheduler;
    scheduler.start();

    // 1. One-shot task executes and reaches COMPLETED.
    std::atomic<int> oneShotCount{0};
    taskguard::TaskCreateRequest oneShotReq;
    oneShotReq.name = "OneShotTest";
    oneShotReq.actionType = taskguard::TaskActionType::CustomMessage;
    oneShotReq.delaySeconds = 0;
    oneShotReq.repeatIntervalSeconds = 0;

    const auto oneShotId = scheduler.scheduleTask(oneShotReq, [&](const taskguard::ScheduledTask&) {
        oneShotCount.fetch_add(1);
        return std::pair<bool, std::string>{true, "Done once"};
    });

    std::this_thread::sleep_for(std::chrono::milliseconds(300));
    TG_ASSERT(oneShotCount.load() == 1, "One-shot task should execute exactly once");

    auto tasks = scheduler.getTasks();
    bool foundCompleted = false;
    for (const auto& t : tasks) {
        if (t.id == oneShotId && t.status == taskguard::TaskStatus::Completed && t.runCount == 1) {
            foundCompleted = true;
        }
    }
    TG_ASSERT(foundCompleted, "One-shot task should be marked COMPLETED with runCount=1");

    // 2. Periodic task runs multiple times and can be cancelled.
    std::atomic<int> periodicCount{0};
    taskguard::TaskCreateRequest periodicReq;
    periodicReq.name = "PeriodicTest";
    periodicReq.delaySeconds = 0;
    periodicReq.repeatIntervalSeconds = 1;

    const auto periodicId = scheduler.scheduleTask(periodicReq, [&](const taskguard::ScheduledTask&) {
        periodicCount.fetch_add(1);
        return std::pair<bool, std::string>{true, "Tick"};
    });

    std::this_thread::sleep_for(std::chrono::milliseconds(1350));
    TG_ASSERT(periodicCount.load() >= 2, "Periodic task should execute at least twice in 1.35s");
    TG_ASSERT(scheduler.cancelTask(periodicId), "Cancelling pending periodic task should succeed");

    const int countAfterCancel = periodicCount.load();
    std::this_thread::sleep_for(std::chrono::milliseconds(1150));
    TG_ASSERT(periodicCount.load() == countAfterCancel, "Cancelled task must not run again");

    // 3. Clear finished tasks removes both.
    const std::size_t cleared = scheduler.clearFinishedTasks();
    TG_ASSERT(cleared == 2, "Both completed and cancelled tasks should be cleared");

    // 4. Clean shutdown with pending future task does not hang.
    taskguard::TaskCreateRequest futureReq;
    futureReq.name = "FutureTask";
    futureReq.delaySeconds = 60;
    scheduler.scheduleTask(futureReq, [](const taskguard::ScheduledTask&) {
        return std::pair<bool, std::string>{true, "Never reached"};
    });
    scheduler.stop();
    TG_ASSERT(true, "Scheduler stopped cleanly with future pending task");
}

