#include "modules/ResourceMonitor.h"
#include "common/StringUtils.h"

#include <algorithm>
#include <chrono>
#include <thread>

namespace taskguard {

ResourceMonitor::ResourceMonitor(ISystemResourceProvider& resourceProvider)
    : resourceProvider_(resourceProvider) {}

double ResourceMonitor::computeCpuPercent(const CpuTimeSample& prev,
                                          const CpuTimeSample& curr) const {
    const std::uint64_t idleDelta =
        (curr.idleTime100ns >= prev.idleTime100ns) ? (curr.idleTime100ns - prev.idleTime100ns) : 0;
    const std::uint64_t kernelDelta =
        (curr.kernelTime100ns >= prev.kernelTime100ns) ? (curr.kernelTime100ns - prev.kernelTime100ns) : 0;
    const std::uint64_t userDelta =
        (curr.userTime100ns >= prev.userTime100ns) ? (curr.userTime100ns - prev.userTime100ns) : 0;

    // On Windows, kernelTime includes idleTime.
    const std::uint64_t total = kernelDelta + userDelta;
    if (total == 0) {
        return 0.0;
    }
    const std::uint64_t busyKernel = (kernelDelta >= idleDelta) ? (kernelDelta - idleDelta) : 0;
    const std::uint64_t busy = busyKernel + userDelta;

    const double percent = (static_cast<double>(busy) * 100.0) / static_cast<double>(total);
    return std::max(0.0, std::min(100.0, percent));
}

SystemResourceSnapshot ResourceMonitor::takeSnapshot() {
    std::lock_guard<std::mutex> lock(mutex_);
    SystemResourceSnapshot snap;
    snap.timestamp = StringUtils::formatTimestamp(StringUtils::currentEpochSeconds());
    snap.logicalCores = resourceProvider_.getLogicalProcessorCount();
    snap.uptimeSeconds = resourceProvider_.getSystemUptimeSeconds();

    MemorySample mem{};
    if (resourceProvider_.sampleMemoryStatus(mem)) {
        snap.totalRamBytes = mem.totalPhysBytes;
        snap.availableRamBytes = mem.availablePhysBytes;
        snap.usedRamBytes =
            (mem.totalPhysBytes >= mem.availablePhysBytes) ? (mem.totalPhysBytes - mem.availablePhysBytes) : 0;
        snap.ramLoadPercent = mem.memoryLoadPercent;
    }

    CpuTimeSample curr{};
    if (resourceProvider_.sampleCpuTimes(curr)) {
        if (!hasPreviousSample_) {
            previousSample_ = curr;
            hasPreviousSample_ = true;
            std::this_thread::sleep_for(std::chrono::milliseconds(250));
            resourceProvider_.sampleCpuTimes(curr);
        }

        const std::uint64_t totalDelta =
            ((curr.kernelTime100ns >= previousSample_.kernelTime100ns)
                 ? (curr.kernelTime100ns - previousSample_.kernelTime100ns) : 0) +
            ((curr.userTime100ns >= previousSample_.userTime100ns)
                 ? (curr.userTime100ns - previousSample_.userTime100ns) : 0);

        if (totalDelta == 0) {
            std::this_thread::sleep_for(std::chrono::milliseconds(200));
            resourceProvider_.sampleCpuTimes(curr);
        }

        snap.cpuUsagePercent = computeCpuPercent(previousSample_, curr);
        previousSample_ = curr;
    }

    return snap;
}

} // namespace taskguard

