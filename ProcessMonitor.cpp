#include "modules/ProcessMonitor.h"
#include "common/StringUtils.h"

#include <algorithm>

namespace taskguard {

ProcessMonitor::ProcessMonitor(ISystemProcessProvider& processProvider)
    : processProvider_(processProvider) {}

std::vector<ProcessInfo> ProcessMonitor::refresh() {
    auto snapshot = processProvider_.enumerateProcesses();
    {
        std::lock_guard<std::mutex> lock(mutex_);
        cachedProcesses_ = snapshot;
    }
    return snapshot;
}

std::vector<ProcessInfo> ProcessMonitor::getProcesses() const {
    std::lock_guard<std::mutex> lock(mutex_);
    return cachedProcesses_;
}

std::vector<ProcessInfo> ProcessMonitor::getSortedProcesses(ProcessSortBy sortBy) const {
    auto list = getProcesses();
    switch (sortBy) {
        case ProcessSortBy::PidAsc:
            std::sort(list.begin(), list.end(), [](const ProcessInfo& a, const ProcessInfo& b) {
                return a.pid < b.pid;
            });
            break;
        case ProcessSortBy::NameAsc:
            std::sort(list.begin(), list.end(), [](const ProcessInfo& a, const ProcessInfo& b) {
                const std::string la = StringUtils::toLower(a.name);
                const std::string lb = StringUtils::toLower(b.name);
                if (la != lb) {
                    return la < lb;
                }
                return a.pid < b.pid;
            });
            break;
        case ProcessSortBy::MemoryDesc:
            std::sort(list.begin(), list.end(), [](const ProcessInfo& a, const ProcessInfo& b) {
                if (a.memoryAccessible != b.memoryAccessible) {
                    return a.memoryAccessible > b.memoryAccessible;
                }
                if (a.workingSetBytes != b.workingSetBytes) {
                    return a.workingSetBytes > b.workingSetBytes;
                }
                return a.pid < b.pid;
            });
            break;
        case ProcessSortBy::ThreadsDesc:
            std::sort(list.begin(), list.end(), [](const ProcessInfo& a, const ProcessInfo& b) {
                if (a.threadCount != b.threadCount) {
                    return a.threadCount > b.threadCount;
                }
                return a.pid < b.pid;
            });
            break;
    }
    return list;
}

std::vector<ProcessInfo> ProcessMonitor::filterByName(const std::string& query) const {
    const auto list = getSortedProcesses(ProcessSortBy::NameAsc);
    std::vector<ProcessInfo> filtered;
    for (const auto& proc : list) {
        if (StringUtils::containsCaseInsensitive(proc.name, query) ||
            std::to_string(proc.pid).find(query) != std::string::npos) {
            filtered.push_back(proc);
        }
    }
    return filtered;
}

std::optional<ProcessInfo> ProcessMonitor::inspectPid(std::uint32_t pid) const {
    return processProvider_.inspectProcess(pid);
}

std::size_t ProcessMonitor::getProcessCount() const {
    std::lock_guard<std::mutex> lock(mutex_);
    return cachedProcesses_.size();
}

} // namespace taskguard

