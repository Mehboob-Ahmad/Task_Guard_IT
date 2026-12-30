#ifndef TASKGUARD_COMMON_MODELS_H
#define TASKGUARD_COMMON_MODELS_H

#include <cstdint>
#include <string>
#include <vector>

namespace taskguard {

// ============================================================================
// Process Monitoring DTOs
// ============================================================================

struct ProcessInfo {
    std::uint32_t pid = 0;
    std::uint32_t parentPid = 0;
    std::string name;
    std::string fullPath;
    std::uint32_t threadCount = 0;
    std::uint64_t workingSetBytes = 0;
    std::uint64_t kernelTime100ns = 0;
    std::uint64_t userTime100ns = 0;
    bool accessDenied = false;
    bool memoryAccessible = false;
    bool running = true;
    std::uint32_t exitCode = 0;
};

enum class ProcessSortBy {
    PidAsc = 0,
    NameAsc = 1,
    MemoryDesc = 2,
    ThreadsDesc = 3
};

// ============================================================================
// Resource Monitoring DTOs
// ============================================================================

struct CpuTimeSample {
    std::uint64_t idleTime100ns = 0;
    std::uint64_t kernelTime100ns = 0; // Includes idle time on Windows GetSystemTimes
    std::uint64_t userTime100ns = 0;
};

struct MemorySample {
    std::uint64_t totalPhysBytes = 0;
    std::uint64_t availablePhysBytes = 0;
    std::uint32_t memoryLoadPercent = 0;
};

struct SystemResourceSnapshot {
    double cpuUsagePercent = 0.0;
    std::uint64_t totalRamBytes = 0;
    std::uint64_t usedRamBytes = 0;
    std::uint64_t availableRamBytes = 0;
    std::uint32_t ramLoadPercent = 0;
    std::uint32_t logicalCores = 0;
    std::uint64_t uptimeSeconds = 0;
    std::string timestamp;
};

// ============================================================================
// Task Scheduling DTOs
// ============================================================================

enum class TaskActionType {
    ResourceSnapshot = 0,
    ProcessCountCheck = 1,
    FileIntegrityCheck = 2,
    FaultWatchdogSweep = 3,
    CustomMessage = 4
};

enum class TaskStatus {
    Pending = 0,
    Running = 1,
    Completed = 2,
    Cancelled = 3,
    Failed = 4
};

struct ScheduledTask {
    std::uint64_t id = 0;
    std::string name;
    TaskActionType actionType = TaskActionType::CustomMessage;
    std::string actionArgument;
    std::uint32_t delaySeconds = 0;
    std::uint32_t repeatIntervalSeconds = 0; // 0 = one-shot
    TaskStatus status = TaskStatus::Pending;
    std::uint32_t runCount = 0;
    std::int64_t nextRunEpoch = 0;
    std::int64_t lastRunEpoch = 0;
    std::string lastResult;
};

struct TaskCreateRequest {
    std::string name;
    TaskActionType actionType = TaskActionType::CustomMessage;
    std::string actionArgument;
    std::uint32_t delaySeconds = 5;
    std::uint32_t repeatIntervalSeconds = 0;
};

// ============================================================================
// File Integrity Monitoring DTOs
// ============================================================================

struct HashResult {
    bool success = false;
    std::string sha256Hex;
    std::uint64_t fileSizeBytes = 0;
    std::int64_t lastWriteEpoch = 0;
    std::string errorMessage;
};

enum class IntegrityStatus {
    Intact = 0,
    Modified = 1,
    Missing = 2,
    ReadError = 3
};

struct IntegrityRecord {
    std::string filePath;
    std::string baselineSha256;
    std::uint64_t fileSizeBytes = 0;
    std::int64_t lastWriteEpoch = 0;
    std::string registeredAt;
};

struct IntegrityCheckResult {
    std::string filePath;
    IntegrityStatus status = IntegrityStatus::ReadError;
    std::string baselineSha256;
    std::string currentSha256;
    std::uint64_t baselineSizeBytes = 0;
    std::uint64_t currentSizeBytes = 0;
    std::string message;
};

// ============================================================================
// Fault Detection & Recovery DTOs
// ============================================================================

enum class FaultType {
    UnexpectedExit = 0,
    MemoryThresholdExceeded = 1,
    HeartbeatTimeout = 2
};

enum class FaultSeverity {
    Warning = 0,
    High = 1,
    Critical = 2
};

enum class RecoveryAction {
    None = 0,
    Terminate = 1,
    Restart = 2,
    TerminateAndRestart = 3
};

struct WatchEntry {
    std::uint32_t pid = 0;
    std::string name;
    std::string executablePath;
    std::string launchArgs;
    std::string recoveryArgs;
    std::uint64_t memoryThresholdMB = 50;
    std::string heartbeatFilePath;
    std::uint32_t heartbeatTimeoutSec = 5;
    bool isManagedDummy = false;
    bool active = true;
};

struct FaultReport {
    std::uint32_t pid = 0;
    std::string processName;
    FaultType faultType = FaultType::UnexpectedExit;
    FaultSeverity severity = FaultSeverity::High;
    std::string summary;
    std::string details;
    RecoveryAction recommendedAction = RecoveryAction::None;
    std::string detectedAt;
};

struct SafetyCheckResult {
    bool allowed = false;
    std::string reason;
};

struct RecoveryPlan {
    FaultReport fault;
    RecoveryAction proposedAction = RecoveryAction::None;
    bool targetAllowed = false;
    std::string guardReason;
    std::string riskExplanation;
};

struct RecoveryResult {
    bool executed = false;
    bool cancelledByUser = false;
    bool blockedByGuard = false;
    std::uint32_t restartedPid = 0;
    std::string message;
};

// ============================================================================
// Deadlock & Resource Management (Banker's Algorithm) DTOs
// ============================================================================

struct BankerState {
    std::size_t processCount = 0;
    std::size_t resourceCount = 0;
    std::vector<int> available;
    std::vector<std::vector<int>> max;
    std::vector<std::vector<int>> allocation;
    std::vector<std::string> processNames;
    std::vector<std::string> resourceNames;
};

struct ProcessConflict {
    std::size_t processIndex = 0;
    std::string processName;
    std::vector<int> unmetNeed;       // max(0, Need[i][j] - Work[j])
    std::vector<int> availableAtStop; // Work vector when deadlock stalled
    std::vector<std::string> holdersSummary;
};

struct SafetyStep {
    std::size_t processIndex = 0;
    std::string processName;
    std::vector<int> need;
    std::vector<int> workBefore;
    std::vector<int> workAfter;
};

struct BankerResult {
    bool validInput = true;
    bool isSafe = false;
    std::vector<std::size_t> safeSequence;
    std::vector<std::vector<int>> need;
    std::vector<SafetyStep> trace;
    std::vector<ProcessConflict> conflicts;
    std::string explanation;
};

struct RequestSimulationResult {
    bool validRequest = true;
    bool granted = false;
    std::string reason;
    BankerState resultingState;
    BankerResult safetyCheck;
};

struct BankerPreset {
    std::string name;
    std::string description;
    BankerState state;
};

} // namespace taskguard

#endif // TASKGUARD_COMMON_MODELS_H

