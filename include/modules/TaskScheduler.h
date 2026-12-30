#ifndef TASKGUARD_MODULES_TASK_SCHEDULER_H
#define TASKGUARD_MODULES_TASK_SCHEDULER_H

#include "common/Models.h"

#include <chrono>
#include <condition_variable>
#include <cstdint>
#include <functional>
#include <mutex>
#include <string>
#include <thread>
#include <utility>
#include <vector>

namespace taskguard {

/**
 * Reliable in-application C++17 task scheduler backed by a single worker
 * thread using std::mutex + std::condition_variable::wait_until.
 *
 * Callbacks return {success, summaryMessage}. Callbacks are NEVER invoked
 * while holding mutex_ to prevent deadlocks or UI stalls.
 */
class TaskScheduler {
public:
    using TaskCallback = std::function<std::pair<bool, std::string>(const ScheduledTask&)>;

    TaskScheduler();
    ~TaskScheduler();

    TaskScheduler(const TaskScheduler&) = delete;
    TaskScheduler& operator=(const TaskScheduler&) = delete;

    void start();
    void stop();

    std::uint64_t scheduleTask(const TaskCreateRequest& request, TaskCallback callback);
    bool cancelTask(std::uint64_t taskId);
    std::size_t clearFinishedTasks();
    std::vector<ScheduledTask> getTasks() const;

private:
    struct InternalTask {
        ScheduledTask info;
        TaskCallback callback;
        std::chrono::steady_clock::time_point nextRunSteady;
    };

    void workerLoop();

    mutable std::mutex mutex_;
    std::condition_variable cv_;
    std::thread worker_;
    bool running_ = false;
    bool stopRequested_ = false;
    std::uint64_t nextTaskId_ = 1;
    std::vector<InternalTask> tasks_;
};

} // namespace taskguard

#endif // TASKGUARD_MODULES_TASK_SCHEDULER_H

