#include "controller/TaskGuardController.h"
#include "common/StringUtils.h"

#include <iomanip>
#include <sstream>

namespace taskguard {

TaskGuardController::TaskGuardController(AuditLogger& auditLogger,
                                         ProcessMonitor& processMonitor,
                                         ResourceMonitor& resourceMonitor,
                                         TaskScheduler& taskScheduler,
                                         FileIntegrityMonitor& fileIntegrityMonitor,
                                         FaultDetector& faultDetector,
                                         RecoveryManager& recoveryManager,
                                         DeadlockAnalyzer& deadlockAnalyzer)
    : auditLogger_(auditLogger),
      processMonitor_(processMonitor),
      resourceMonitor_(resourceMonitor),
      taskScheduler_(taskScheduler),
      fileIntegrityMonitor_(fileIntegrityMonitor),
      faultDetector_(faultDetector),
      recoveryManager_(recoveryManager),
      deadlockAnalyzer_(deadlockAnalyzer) {}

std::vector<ProcessInfo> TaskGuardController::refreshProcesses() {
    auto list = processMonitor_.refresh();
    auditLogger_.info("ProcessMonitor", "Refreshed process list (" + std::to_string(list.size()) + " processes).");
    return list;
}

std::vector<ProcessInfo> TaskGuardController::listProcesses(ProcessSortBy sortBy) {
    if (processMonitor_.getProcessCount() == 0) {
        processMonitor_.refresh();
    }
    return processMonitor_.getSortedProcesses(sortBy);
}

std::vector<ProcessInfo> TaskGuardController::searchProcesses(const std::string& query) {
    if (processMonitor_.getProcessCount() == 0) {
        processMonitor_.refresh();
    }
    return processMonitor_.filterByName(query);
}

std::optional<ProcessInfo> TaskGuardController::inspectProcess(std::uint32_t pid) {
    return processMonitor_.inspectPid(pid);
}

SystemResourceSnapshot TaskGuardController::captureResourceSnapshot() {
    return resourceMonitor_.takeSnapshot();
}

std::uint64_t TaskGuardController::scheduleTask(const TaskCreateRequest& request) {
    const std::uint64_t id = taskScheduler_.scheduleTask(
        request,
        [this](const ScheduledTask& task) {
            return executeScheduledAction(task);
        });
    auditLogger_.info("TaskScheduler",
                      "Scheduled task #" + std::to_string(id) + " '" + request.name +
                          "' (" + StringUtils::taskActionToString(request.actionType) +
                          ", delay=" + std::to_string(request.delaySeconds) +
                          "s, repeat=" + std::to_string(request.repeatIntervalSeconds) + "s).");
    return id;
}

std::vector<ScheduledTask> TaskGuardController::getScheduledTasks() const {
    return taskScheduler_.getTasks();
}

bool TaskGuardController::cancelScheduledTask(std::uint64_t taskId) {
    const bool ok = taskScheduler_.cancelTask(taskId);
    if (ok) {
        auditLogger_.info("TaskScheduler", "Cancelled task #" + std::to_string(taskId) + ".");
    }
    return ok;
}

std::size_t TaskGuardController::clearFinishedTasks() {
    return taskScheduler_.clearFinishedTasks();
}

std::optional<IntegrityRecord> TaskGuardController::registerIntegrityBaseline(
    const std::string& filePath,
    std::string& errorOut) {
    return fileIntegrityMonitor_.registerBaseline(filePath, errorOut);
}

bool TaskGuardController::removeIntegrityBaseline(const std::string& filePath) {
    return fileIntegrityMonitor_.removeBaseline(filePath);
}

std::vector<IntegrityRecord> TaskGuardController::getIntegrityBaselines() const {
    return fileIntegrityMonitor_.getBaselines();
}

IntegrityCheckResult TaskGuardController::verifyIntegrityFile(const std::string& filePath) {
    return fileIntegrityMonitor_.verifyFile(filePath);
}

std::vector<IntegrityCheckResult> TaskGuardController::verifyAllIntegrityBaselines() {
    return fileIntegrityMonitor_.verifyAll();
}

std::optional<std::uint32_t> TaskGuardController::launchDummyWorker(
    const std::string& mode,
    std::uint32_t afterSeconds,
    std::uint32_t allocMB,
    std::uint64_t memoryThresholdMB,
    std::uint32_t heartbeatTimeoutSec,
    std::string& errorOut) {
    return faultDetector_.launchControlledDummy(
        mode, afterSeconds, allocMB, memoryThresholdMB, heartbeatTimeoutSec, errorOut);
}

bool TaskGuardController::watchExistingProcess(std::uint32_t pid,
                                               std::uint64_t memoryThresholdMB,
                                               std::string& errorOut) {
    const auto info = processMonitor_.inspectPid(pid);
    if (!info.has_value()) {
        errorOut = "Could not inspect PID " + std::to_string(pid) + ".";
        return false;
    }
    WatchEntry entry;
    entry.pid = info->pid;
    entry.name = info->name;
    entry.executablePath = info->fullPath;
    entry.memoryThresholdMB = memoryThresholdMB;
    entry.isManagedDummy = false;
    entry.active = true;
    return faultDetector_.addWatchEntry(entry);
}

bool TaskGuardController::removeWatchedProcess(std::uint32_t pid) {
    return faultDetector_.removeWatchEntry(pid);
}

std::vector<WatchEntry> TaskGuardController::getWatchlist() const {
    return faultDetector_.getWatchlist();
}

std::vector<RecoveryPlan> TaskGuardController::scanFaultsAndPlanRecovery() {
    const auto faults = faultDetector_.scanWatchlist();
    std::vector<RecoveryPlan> plans;
    plans.reserve(faults.size());
    for (const auto& fault : faults) {
        const auto entryOpt = faultDetector_.getWatchEntry(fault.pid);
        WatchEntry fallback;
        fallback.pid = fault.pid;
        fallback.name = fault.processName;
        plans.push_back(recoveryManager_.buildRecoveryPlan(
            fault, entryOpt.has_value() ? *entryOpt : fallback));
    }
    return plans;
}

RecoveryResult TaskGuardController::executeRecoveryPlan(const RecoveryPlan& plan,
                                                        bool userConfirmed) {
    const auto entryOpt = faultDetector_.getWatchEntry(plan.fault.pid);
    WatchEntry fallback;
    fallback.pid = plan.fault.pid;
    fallback.name = plan.fault.processName;
    const WatchEntry& entry = entryOpt.has_value() ? *entryOpt : fallback;

    auto result = recoveryManager_.executeRecovery(plan, entry, userConfirmed);
    if (result.executed && result.restartedPid != 0) {
        faultDetector_.updateWatchPid(plan.fault.pid, result.restartedPid, entry.recoveryArgs);
    }
    return result;
}

std::vector<BankerPreset> TaskGuardController::getDeadlockPresets() const {
    return deadlockAnalyzer_.getPresets();
}

BankerResult TaskGuardController::analyzeBankerState(const BankerState& state) const {
    const auto res = deadlockAnalyzer_.runSafetyCheck(state);
    auditLogger_.info("DeadlockAnalyzer", res.explanation);
    return res;
}

RequestSimulationResult TaskGuardController::simulateBankerRequest(
    const BankerState& state,
    std::size_t processIndex,
    const std::vector<int>& request) const {
    const auto res = deadlockAnalyzer_.simulateResourceRequest(state, processIndex, request);
    auditLogger_.info("DeadlockAnalyzer", res.reason);
    return res;
}

std::pair<bool, std::string> TaskGuardController::executeScheduledAction(const ScheduledTask& task) {
    std::string summary;
    bool ok = true;

    switch (task.actionType) {
        case TaskActionType::ResourceSnapshot: {
            const auto snap = resourceMonitor_.takeSnapshot();
            std::ostringstream oss;
            oss << std::fixed << std::setprecision(1)
                << "CPU=" << snap.cpuUsagePercent << "%, RAM=" << snap.ramLoadPercent
                << "% (" << StringUtils::formatBytes(snap.availableRamBytes) << " free)";
            summary = oss.str();
            break;
        }
        case TaskActionType::ProcessCountCheck: {
            const auto procs = processMonitor_.refresh();
            summary = "Active processes: " + std::to_string(procs.size());
            break;
        }
        case TaskActionType::FileIntegrityCheck: {
            const auto results = fileIntegrityMonitor_.verifyAll();
            if (results.empty()) {
                summary = "No baselines registered.";
            } else {
                std::size_t modified = 0;
                std::size_t missing = 0;
                for (const auto& r : results) {
                    if (r.status == IntegrityStatus::Modified) ++modified;
                    else if (r.status == IntegrityStatus::Missing) ++missing;
                }
                summary = "Checked " + std::to_string(results.size()) +
                          " file(s): modified=" + std::to_string(modified) +
                          ", missing=" + std::to_string(missing);
                ok = (modified == 0 && missing == 0);
            }
            break;
        }
        case TaskActionType::FaultWatchdogSweep: {
            const auto faults = faultDetector_.scanWatchlist();
            summary = "Watchlist sweep: " + std::to_string(faults.size()) + " fault(s) detected" +
                      (faults.empty() ? "." : " (no auto-termination; user confirmation required).");
            ok = faults.empty();
            break;
        }
        case TaskActionType::CustomMessage: {
            summary = task.actionArgument.empty()
                          ? "Notification triggered."
                          : "Note: " + task.actionArgument;
            break;
        }
    }

    auditLogger_.info("TaskScheduler",
                      "Executed task #" + std::to_string(task.id) + " '" + task.name + "' -> " + summary);
    return {ok, summary};
}

std::vector<std::string> TaskGuardController::getRecentAuditLogs(std::size_t maxLines) const {
    return auditLogger_.readRecentEntries(maxLines);
}

std::string TaskGuardController::getAuditLogPath() const {
    return auditLogger_.getLogFilePath();
}

void TaskGuardController::logSessionEvent(const std::string& message) {
    auditLogger_.info("Controller", message);
}

} // namespace taskguard

