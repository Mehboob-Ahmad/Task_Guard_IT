#ifndef TASKGUARD_CONTROLLER_TASKGUARD_CONTROLLER_H
#define TASKGUARD_CONTROLLER_TASKGUARD_CONTROLLER_H

#include "common/AuditLogger.h"
#include "modules/DeadlockAnalyzer.h"
#include "modules/FaultDetector.h"
#include "modules/FileIntegrityMonitor.h"
#include "modules/ProcessMonitor.h"
#include "modules/RecoveryManager.h"
#include "modules/ResourceMonitor.h"
#include "modules/TaskScheduler.h"

#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <vector>

namespace taskguard {

/**
 * Central application facade/controller coordinating all core modules,
 * request validation, confirmation gates, and audit logging.
 */
class TaskGuardController {
public:
    TaskGuardController(AuditLogger& auditLogger,
                        ProcessMonitor& processMonitor,
                        ResourceMonitor& resourceMonitor,
                        TaskScheduler& taskScheduler,
                        FileIntegrityMonitor& fileIntegrityMonitor,
                        FaultDetector& faultDetector,
                        RecoveryManager& recoveryManager,
                        DeadlockAnalyzer& deadlockAnalyzer);

    // Module 1: Process Monitoring
    std::vector<ProcessInfo> refreshProcesses();
    std::vector<ProcessInfo> listProcesses(ProcessSortBy sortBy);
    std::vector<ProcessInfo> searchProcesses(const std::string& query);
    std::optional<ProcessInfo> inspectProcess(std::uint32_t pid);

    // Module 2: Resource Monitoring
    SystemResourceSnapshot captureResourceSnapshot();

    // Module 3: Task Scheduling
    std::uint64_t scheduleTask(const TaskCreateRequest& request);
    std::vector<ScheduledTask> getScheduledTasks() const;
    bool cancelScheduledTask(std::uint64_t taskId);
    std::size_t clearFinishedTasks();

    // Module 4: File Integrity Monitoring
    std::optional<IntegrityRecord> registerIntegrityBaseline(const std::string& filePath,
                                                             std::string& errorOut);
    bool removeIntegrityBaseline(const std::string& filePath);
    std::vector<IntegrityRecord> getIntegrityBaselines() const;
    IntegrityCheckResult verifyIntegrityFile(const std::string& filePath);
    std::vector<IntegrityCheckResult> verifyAllIntegrityBaselines();

    // Module 5: Fault Detection & Controlled Recovery
    std::optional<std::uint32_t> launchDummyWorker(const std::string& mode,
                                                   std::uint32_t afterSeconds,
                                                   std::uint32_t allocMB,
                                                   std::uint64_t memoryThresholdMB,
                                                   std::uint32_t heartbeatTimeoutSec,
                                                   std::string& errorOut);
    bool watchExistingProcess(std::uint32_t pid,
                              std::uint64_t memoryThresholdMB,
                              std::string& errorOut);
    bool removeWatchedProcess(std::uint32_t pid);
    std::vector<WatchEntry> getWatchlist() const;
    std::vector<RecoveryPlan> scanFaultsAndPlanRecovery();
    RecoveryResult executeRecoveryPlan(const RecoveryPlan& plan, bool userConfirmed);

    // Module 6: Deadlock & Resource Management (Banker's Algorithm)
    std::vector<BankerPreset> getDeadlockPresets() const;
    BankerResult analyzeBankerState(const BankerState& state) const;
    RequestSimulationResult simulateBankerRequest(const BankerState& state,
                                                  std::size_t processIndex,
                                                  const std::vector<int>& request) const;

    std::vector<std::string> getRecentAuditLogs(std::size_t maxLines = 25) const;
    std::string getAuditLogPath() const;
    void logSessionEvent(const std::string& message);

private:
    std::pair<bool, std::string> executeScheduledAction(const ScheduledTask& task);

    AuditLogger& auditLogger_;
    ProcessMonitor& processMonitor_;
    ResourceMonitor& resourceMonitor_;
    TaskScheduler& taskScheduler_;
    FileIntegrityMonitor& fileIntegrityMonitor_;
    FaultDetector& faultDetector_;
    RecoveryManager& recoveryManager_;
    DeadlockAnalyzer& deadlockAnalyzer_;
};

} // namespace taskguard

#endif // TASKGUARD_CONTROLLER_TASKGUARD_CONTROLLER_H

