#include "modules/TaskScheduler.h"
#include "common/StringUtils.h"

#include <algorithm>
#include <exception>
#include <stdexcept>

namespace taskguard {

TaskScheduler::TaskScheduler() = default;

TaskScheduler::~TaskScheduler() {
    stop();
}

void TaskScheduler::start() {
    std::lock_guard<std::mutex> lock(mutex_);
    if (running_) {
        return;
    }
    stopRequested_ = false;
    running_ = true;
    worker_ = std::thread(&TaskScheduler::workerLoop, this);
}

void TaskScheduler::stop() {
    std::thread toJoin;
    {
        std::lock_guard<std::mutex> lock(mutex_);
        if (!running_) {
            return;
        }
        stopRequested_ = true;
        cv_.notify_all();
        toJoin = std::move(worker_);
        running_ = false;
    }
    if (toJoin.joinable()) {
        toJoin.join();
    }
}

std::uint64_t TaskScheduler::scheduleTask(const TaskCreateRequest& request, TaskCallback callback) {
    if (!callback) {
        throw std::invalid_argument("Task callback cannot be empty.");
    }
    if (StringUtils::trim(request.name).empty()) {
        throw std::invalid_argument("Task name cannot be empty.");
    }

    std::uint64_t id = 0;
    {
        std::lock_guard<std::mutex> lock(mutex_);
        id = nextTaskId_++;

        InternalTask entry;
        entry.info.id = id;
        entry.info.name = StringUtils::trim(request.name);
        entry.info.actionType = request.actionType;
        entry.info.actionArgument = request.actionArgument;
        entry.info.delaySeconds = request.delaySeconds;
        entry.info.repeatIntervalSeconds = request.repeatIntervalSeconds;
        entry.info.status = TaskStatus::Pending;
        entry.info.runCount = 0;
        entry.info.nextRunEpoch = StringUtils::currentEpochSeconds() + static_cast<std::int64_t>(request.delaySeconds);
        entry.info.lastRunEpoch = 0;
        entry.info.lastResult = "Queued";
        entry.callback = std::move(callback);
        entry.nextRunSteady = std::chrono::steady_clock::now() + std::chrono::seconds(request.delaySeconds);

        tasks_.push_back(std::move(entry));
        cv_.notify_all();
    }
    return id;
}

bool TaskScheduler::cancelTask(std::uint64_t taskId) {
    std::lock_guard<std::mutex> lock(mutex_);
    for (auto& t : tasks_) {
        if (t.info.id == taskId) {
            if (t.info.status == TaskStatus::Pending) {
                t.info.status = TaskStatus::Cancelled;
                t.info.nextRunEpoch = 0;
                t.info.lastResult = "Cancelled by user.";
                cv_.notify_all();
                return true;
            }
            return false;
        }
    }
    return false;
}

std::size_t TaskScheduler::clearFinishedTasks() {
    std::lock_guard<std::mutex> lock(mutex_);
    const std::size_t before = tasks_.size();
    tasks_.erase(
        std::remove_if(tasks_.begin(), tasks_.end(), [](const InternalTask& t) {
            return t.info.status == TaskStatus::Completed ||
                   t.info.status == TaskStatus::Cancelled ||
                   t.info.status == TaskStatus::Failed;
        }),
        tasks_.end());
    return before - tasks_.size();
}

std::vector<ScheduledTask> TaskScheduler::getTasks() const {
    std::lock_guard<std::mutex> lock(mutex_);
    std::vector<ScheduledTask> snapshot;
    snapshot.reserve(tasks_.size());
    for (const auto& t : tasks_) {
        snapshot.push_back(t.info);
    }
    return snapshot;
}

void TaskScheduler::workerLoop() {
    while (true) {
        ScheduledTask taskToRun;
        TaskCallback callbackToRun;

        {
            std::unique_lock<std::mutex> lock(mutex_);

            // Find the earliest pending task.
            std::size_t nextIdx = tasks_.size();
            for (std::size_t i = 0; i < tasks_.size(); ++i) {
                if (tasks_[i].info.status != TaskStatus::Pending) {
                    continue;
                }
                if (nextIdx == tasks_.size() || tasks_[i].nextRunSteady < tasks_[nextIdx].nextRunSteady) {
                    nextIdx = i;
                }
            }

            if (stopRequested_) {
                return;
            }

            if (nextIdx == tasks_.size()) {
                cv_.wait(lock, [this]() {
                    if (stopRequested_) {
                        return true;
                    }
                    for (const auto& t : tasks_) {
                        if (t.info.status == TaskStatus::Pending) {
                            return true;
                        }
                    }
                    return false;
                });
                continue;
            }

            const auto now = std::chrono::steady_clock::now();
            if (tasks_[nextIdx].nextRunSteady > now) {
                cv_.wait_until(lock, tasks_[nextIdx].nextRunSteady);
                continue;
            }

            // Task is due: mark Running and copy out before releasing mutex.
            tasks_[nextIdx].info.status = TaskStatus::Running;
            taskToRun = tasks_[nextIdx].info;
            callbackToRun = tasks_[nextIdx].callback;
        }

        // Execute callback outside the lock.
        bool ok = false;
        std::string resultMessage;
        try {
            const auto outcome = callbackToRun(taskToRun);
            ok = outcome.first;
            resultMessage = outcome.second;
        } catch (const std::exception& ex) {
            ok = false;
            resultMessage = std::string("Exception: ") + ex.what();
        } catch (...) {
            ok = false;
            resultMessage = "Unknown exception during task execution.";
        }

        // Update task state after execution.
        {
            std::lock_guard<std::mutex> lock(mutex_);
            for (auto& t : tasks_) {
                if (t.info.id != taskToRun.id) {
                    continue;
                }
                t.info.runCount += 1;
                t.info.lastRunEpoch = StringUtils::currentEpochSeconds();
                t.info.lastResult = resultMessage;

                if (t.info.status == TaskStatus::Cancelled) {
                    t.info.nextRunEpoch = 0;
                } else if (t.info.repeatIntervalSeconds > 0 && !stopRequested_) {
                    t.info.status = TaskStatus::Pending;
                    t.nextRunSteady = std::chrono::steady_clock::now() +
                                      std::chrono::seconds(t.info.repeatIntervalSeconds);
                    t.info.nextRunEpoch = StringUtils::currentEpochSeconds() +
                                          static_cast<std::int64_t>(t.info.repeatIntervalSeconds);
                } else {
                    t.info.status = ok ? TaskStatus::Completed : TaskStatus::Failed;
                    t.info.nextRunEpoch = 0;
                }
                break;
            }
        }
    }
}

} // namespace taskguard
