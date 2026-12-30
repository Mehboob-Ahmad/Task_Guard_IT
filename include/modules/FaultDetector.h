#ifndef TASKGUARD_MODULES_FAULT_DETECTOR_H
#define TASKGUARD_MODULES_FAULT_DETECTOR_H

#include "common/AuditLogger.h"
#include "common/Models.h"
#include "platform/ISystemProcessProvider.h"

#include <cstdint>
#include <mutex>
#include <optional>
#include <string>
#include <vector>

namespace taskguard {

/**
 * Watches user-selected processes (including managed taskguard_dummy.exe
 * instances) and detects unexpected exits, memory threshold breaches, and
 * heartbeat timeouts.
 */
class FaultDetector {
public:
    FaultDetector(ISystemProcessProvider& processProvider,
                  AuditLogger& auditLogger);

    bool addWatchEntry(const WatchEntry& entry);
    bool removeWatchEntry(std::uint32_t pid);
    void updateWatchPid(std::uint32_t oldPid, std::uint32_t newPid, const std::string& newArgs);
    std::vector<WatchEntry> getWatchlist() const;
    std::optional<WatchEntry> getWatchEntry(std::uint32_t pid) const;

    std::optional<std::uint32_t> launchControlledDummy(
        const std::string& mode,
        std::uint32_t afterSeconds,
        std::uint32_t allocMB,
        std::uint64_t memoryThresholdMB,
        std::uint32_t heartbeatTimeoutSec,
        std::string& errorOut);

    std::vector<FaultReport> scanWatchlist();

private:
    std::optional<std::int64_t> readHeartbeatEpoch(const std::string& heartbeatPath) const;

    ISystemProcessProvider& processProvider_;
    AuditLogger& auditLogger_;
    mutable std::mutex mutex_;
    std::vector<WatchEntry> watchlist_;
    std::uint64_t nextDummyCounter_ = 1;
};

} // namespace taskguard

#endif // TASKGUARD_MODULES_FAULT_DETECTOR_H

