#ifndef TASKGUARD_PLATFORM_WIN32_RESOURCE_ADAPTER_H
#define TASKGUARD_PLATFORM_WIN32_RESOURCE_ADAPTER_H

#include "platform/ISystemResourceProvider.h"

namespace taskguard {

/**
 * Native Windows implementation of ISystemResourceProvider using
 * GetSystemTimes, GlobalMemoryStatusEx, GetSystemInfo, and GetTickCount64.
 */
class Win32ResourceAdapter final : public ISystemResourceProvider {
public:
    bool sampleCpuTimes(CpuTimeSample& sampleOut) override;
    bool sampleMemoryStatus(MemorySample& sampleOut) override;
    std::uint32_t getLogicalProcessorCount() override;
    std::uint64_t getSystemUptimeSeconds() override;
};

} // namespace taskguard

#endif // TASKGUARD_PLATFORM_WIN32_RESOURCE_ADAPTER_H

