#ifndef TASKGUARD_MODULES_RESOURCE_MONITOR_H
#define TASKGUARD_MODULES_RESOURCE_MONITOR_H

#include "common/Models.h"
#include "platform/ISystemResourceProvider.h"

#include <mutex>

namespace taskguard {

/**
 * Computes system-wide CPU utilization (using proper GetSystemTimes delta
 * arithmetic subtracting idle time from kernel time) and physical RAM metrics.
 */
class ResourceMonitor {
public:
    explicit ResourceMonitor(ISystemResourceProvider& resourceProvider);

    SystemResourceSnapshot takeSnapshot();

private:
    double computeCpuPercent(const CpuTimeSample& prev, const CpuTimeSample& curr) const;

    ISystemResourceProvider& resourceProvider_;
    mutable std::mutex mutex_;
    bool hasPreviousSample_ = false;
    CpuTimeSample previousSample_{};
};

} // namespace taskguard

#endif // TASKGUARD_MODULES_RESOURCE_MONITOR_H

