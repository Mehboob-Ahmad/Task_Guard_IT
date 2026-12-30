#ifndef TASKGUARD_MODULES_PROCESS_MONITOR_H
#define TASKGUARD_MODULES_PROCESS_MONITOR_H

#include "common/Models.h"
#include "platform/ISystemProcessProvider.h"

#include <cstdint>
#include <mutex>
#include <optional>
#include <string>
#include <vector>

namespace taskguard {

/**
 * Pure C++17 process monitoring module. Delegates all OS calls to
 * ISystemProcessProvider and caches the latest process snapshot.
 */
class ProcessMonitor {
public:
    explicit ProcessMonitor(ISystemProcessProvider& processProvider);

    std::vector<ProcessInfo> refresh();
    std::vector<ProcessInfo> getProcesses() const;
    std::vector<ProcessInfo> getSortedProcesses(ProcessSortBy sortBy) const;
    std::vector<ProcessInfo> filterByName(const std::string& query) const;
    std::optional<ProcessInfo> inspectPid(std::uint32_t pid) const;
    std::size_t getProcessCount() const;

private:
    ISystemProcessProvider& processProvider_;
    mutable std::mutex mutex_;
    std::vector<ProcessInfo> cachedProcesses_;
};

} // namespace taskguard

#endif // TASKGUARD_MODULES_PROCESS_MONITOR_H

