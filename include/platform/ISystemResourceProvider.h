#ifndef TASKGUARD_PLATFORM_ISYSTEM_RESOURCE_PROVIDER_H
#define TASKGUARD_PLATFORM_ISYSTEM_RESOURCE_PROVIDER_H

#include "common/Models.h"

#include <cstdint>

namespace taskguard {

/**
 * Abstract operating-system interface for sampling CPU time counters,
 * physical memory statistics, logical processor count, and uptime.
 */
class ISystemResourceProvider {
public:
    virtual ~ISystemResourceProvider() = default;

    virtual bool sampleCpuTimes(CpuTimeSample& sampleOut) = 0;
    virtual bool sampleMemoryStatus(MemorySample& sampleOut) = 0;
    virtual std::uint32_t getLogicalProcessorCount() = 0;
    virtual std::uint64_t getSystemUptimeSeconds() = 0;
};

} // namespace taskguard

#endif // TASKGUARD_PLATFORM_ISYSTEM_RESOURCE_PROVIDER_H

