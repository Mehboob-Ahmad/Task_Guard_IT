#include "modules/FaultDetector.h"
#include "common/StringUtils.h"

#include <algorithm>
#include <filesystem>
#include <fstream>
#include <sstream>

namespace taskguard {

FaultDetector::FaultDetector(ISystemProcessProvider& processProvider,
                             AuditLogger& auditLogger)
    : processProvider_(processProvider),
      auditLogger_(auditLogger) {}

bool FaultDetector::addWatchEntry(const WatchEntry& entry) {
    if (entry.pid == 0) {
        return false;
    }
    std::lock_guard<std::mutex> lock(mutex_);
    for (auto& existing : watchlist_) {
        if (existing.pid == entry.pid) {
            existing = entry;
            return true;
        }
    }
    watchlist_.push_back(entry);
    auditLogger_.info("FaultDetector",
                      "Added PID " + std::to_string(entry.pid) + " ('" + entry.name + "') to watchlist.");
    return true;
}

bool FaultDetector::removeWatchEntry(std::uint32_t pid) {
    std::lock_guard<std::mutex> lock(mutex_);
    const auto before = watchlist_.size();
    watchlist_.erase(
        std::remove_if(watchlist_.begin(), watchlist_.end(), [pid](const WatchEntry& e) {
            return e.pid == pid;
        }),
        watchlist_.end());
    const bool removed = watchlist_.size() < before;
    if (removed) {
        auditLogger_.info("FaultDetector", "Removed PID " + std::to_string(pid) + " from watchlist.");
    }
    return removed;
}

void FaultDetector::updateWatchPid(std::uint32_t oldPid,
                                   std::uint32_t newPid,
                                   const std::string& newArgs) {
    std::lock_guard<std::mutex> lock(mutex_);
    for (auto& e : watchlist_) {
        if (e.pid == oldPid) {
            e.pid = newPid;
            if (!newArgs.empty()) {
                e.launchArgs = newArgs;
            }
            e.active = true;
            break;
        }
    }
}

std::vector<WatchEntry> FaultDetector::getWatchlist() const {
    std::lock_guard<std::mutex> lock(mutex_);
    return watchlist_;
}

std::optional<WatchEntry> FaultDetector::getWatchEntry(std::uint32_t pid) const {
    std::lock_guard<std::mutex> lock(mutex_);
    for (const auto& e : watchlist_) {
        if (e.pid == pid) {
            return e;
        }
    }
    return std::nullopt;
}

std::optional<std::uint32_t> FaultDetector::launchControlledDummy(
    const std::string& mode,
    std::uint32_t afterSeconds,
    std::uint32_t allocMB,
    std::uint64_t memoryThresholdMB,
    std::uint32_t heartbeatTimeoutSec,
    std::string& errorOut) {
    const std::string normalizedMode = StringUtils::toLower(StringUtils::trim(mode));
    if (normalizedMode != "normal" && normalizedMode != "crash" &&
        normalizedMode != "hang" && normalizedMode != "highmem") {
        errorOut = "Invalid mode. Choose normal, crash, hang, or highmem.";
        return std::nullopt;
    }

    const std::filesystem::path exeDir(processProvider_.getCurrentExecutableDirectory());
    const std::filesystem::path dummyPath = exeDir / "taskguard_dummy.exe";
    std::error_code ec;
    if (!std::filesystem::exists(dummyPath, ec)) {
        errorOut = "Controlled test worker not found at: " + dummyPath.string();
        return std::nullopt;
    }

    std::uint64_t instanceNum = 0;
    {
        std::lock_guard<std::mutex> lock(mutex_);
        instanceNum = nextDummyCounter_++;
    }

    const std::filesystem::path hbDir = std::filesystem::path("data");
    std::filesystem::create_directories(hbDir, ec);
    const std::filesystem::path hbPath = std::filesystem::absolute(
        hbDir / ("dummy_hb_" + std::to_string(instanceNum) + ".txt"), ec);

    std::ostringstream launchArgs;
    launchArgs << "--mode=" << normalizedMode
               << " --after=" << afterSeconds
               << " --mb=" << allocMB
               << " --heartbeat=\"" << hbPath.string() << "\"";

    std::ostringstream recoveryArgs;
    recoveryArgs << "--mode=normal"
                 << " --heartbeat=\"" << hbPath.string() << "\"";

    const auto launchedPid = processProvider_.launchProcess(dummyPath.string(), launchArgs.str(), errorOut);
    if (!launchedPid.has_value()) {
        return std::nullopt;
    }

    WatchEntry entry;
    entry.pid = *launchedPid;
    entry.name = "taskguard_dummy.exe";
    entry.executablePath = dummyPath.string();
    entry.launchArgs = launchArgs.str();
    entry.recoveryArgs = recoveryArgs.str();
    entry.memoryThresholdMB = memoryThresholdMB;
    entry.heartbeatFilePath = hbPath.string();
    entry.heartbeatTimeoutSec = heartbeatTimeoutSec;
    entry.isManagedDummy = true;
    entry.active = true;

    addWatchEntry(entry);
    auditLogger_.info("FaultDetector",
                      "Launched controlled dummy PID " + std::to_string(*launchedPid) +
                          " in mode='" + normalizedMode + "'.");
    return launchedPid;
}

std::optional<std::int64_t> FaultDetector::readHeartbeatEpoch(const std::string& heartbeatPath) const {
    if (heartbeatPath.empty()) {
        return std::nullopt;
    }
    std::ifstream in{std::filesystem::path(heartbeatPath)};
    if (!in.is_open()) {
        return std::nullopt;
    }
    std::int64_t epoch = 0;
    if (in >> epoch) {
        return epoch;
    }
    return std::nullopt;
}

std::vector<FaultReport> FaultDetector::scanWatchlist() {
    std::vector<WatchEntry> snapshot;
    {
        std::lock_guard<std::mutex> lock(mutex_);
        snapshot = watchlist_;
    }

    std::vector<FaultReport> reports;
    const std::string nowStr = StringUtils::formatTimestamp(StringUtils::currentEpochSeconds());

    for (const auto& entry : snapshot) {
        if (!entry.active) {
            continue;
        }

        std::uint32_t exitCode = 0;
        const bool running = processProvider_.isProcessRunning(entry.pid, exitCode);
        if (!running) {
            FaultReport rep;
            rep.pid = entry.pid;
            rep.processName = entry.name;
            rep.faultType = FaultType::UnexpectedExit;
            rep.severity = (exitCode != 0) ? FaultSeverity::Critical : FaultSeverity::High;
            rep.summary = (exitCode != 0)
                              ? ("Process crashed with exit code " + std::to_string(exitCode))
                              : "Watched process is no longer running.";
            rep.details = "PID " + std::to_string(entry.pid) + " ('" + entry.name +
                          "') exited unexpectedly. Exit code: " + std::to_string(exitCode) + ".";
            rep.recommendedAction = !entry.executablePath.empty()
                                        ? RecoveryAction::Restart
                                        : RecoveryAction::None;
            rep.detectedAt = nowStr;
            auditLogger_.warn("FaultDetector", "FAULT [" + rep.processName + " PID " +
                                                   std::to_string(rep.pid) + "] " + rep.summary);
            reports.push_back(std::move(rep));
            continue;
        }

        // Check working-set memory threshold if configured and accessible.
        if (entry.memoryThresholdMB > 0) {
            const auto info = processProvider_.inspectProcess(entry.pid);
            if (info.has_value() && info->memoryAccessible) {
                const std::uint64_t thresholdBytes = entry.memoryThresholdMB * 1024ULL * 1024ULL;
                if (info->workingSetBytes > thresholdBytes) {
                    FaultReport rep;
                    rep.pid = entry.pid;
                    rep.processName = entry.name;
                    rep.faultType = FaultType::MemoryThresholdExceeded;
                    rep.severity = FaultSeverity::High;
                    rep.summary = "Memory usage " + StringUtils::formatBytes(info->workingSetBytes) +
                                  " exceeded threshold " + std::to_string(entry.memoryThresholdMB) + " MB";
                    rep.details = "PID " + std::to_string(entry.pid) + " is consuming more RAM than configured limit.";
                    rep.recommendedAction = entry.isManagedDummy
                                                ? RecoveryAction::TerminateAndRestart
                                                : RecoveryAction::Terminate;
                    rep.detectedAt = nowStr;
                    auditLogger_.warn("FaultDetector", "FAULT [" + rep.processName + " PID " +
                                                           std::to_string(rep.pid) + "] " + rep.summary);
                    reports.push_back(std::move(rep));
                    continue;
                }
            }
        }

        // Check heartbeat staleness for managed workers with a heartbeat file.
        if (!entry.heartbeatFilePath.empty() && entry.heartbeatTimeoutSec > 0) {
            const auto lastBeat = readHeartbeatEpoch(entry.heartbeatFilePath);
            if (lastBeat.has_value()) {
                const std::int64_t age = StringUtils::currentEpochSeconds() - *lastBeat;
                if (age > static_cast<std::int64_t>(entry.heartbeatTimeoutSec)) {
                    FaultReport rep;
                    rep.pid = entry.pid;
                    rep.processName = entry.name;
                    rep.faultType = FaultType::HeartbeatTimeout;
                    rep.severity = FaultSeverity::High;
                    rep.summary = "No heartbeat for " + std::to_string(age) +
                                  "s (timeout: " + std::to_string(entry.heartbeatTimeoutSec) + "s)";
                    rep.details = "PID " + std::to_string(entry.pid) +
                                  " appears hung/unresponsive; heartbeat file stopped updating.";
                    rep.recommendedAction = entry.isManagedDummy
                                                ? RecoveryAction::TerminateAndRestart
                                                : RecoveryAction::Terminate;
                    rep.detectedAt = nowStr;
                    auditLogger_.warn("FaultDetector", "FAULT [" + rep.processName + " PID " +
                                                           std::to_string(rep.pid) + "] " + rep.summary);
                    reports.push_back(std::move(rep));
                }
            }
        }
    }

    return reports;
}

} // namespace taskguard

