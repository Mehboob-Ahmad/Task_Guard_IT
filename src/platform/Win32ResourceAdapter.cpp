#include "platform/Win32ResourceAdapter.h"

#include <windows.h>

namespace taskguard {

namespace {

std::uint64_t fileTimeToUint64(const FILETIME& ft) {
    ULARGE_INTEGER uli{};
    uli.LowPart = ft.dwLowDateTime;
    uli.HighPart = ft.dwHighDateTime;
    return uli.QuadPart;
}

} // namespace

bool Win32ResourceAdapter::sampleCpuTimes(CpuTimeSample& sampleOut) {
    FILETIME idle{}, kernel{}, user{};
    if (GetSystemTimes(&idle, &kernel, &user) == 0) {
        return false;
    }
    sampleOut.idleTime100ns = fileTimeToUint64(idle);
    sampleOut.kernelTime100ns = fileTimeToUint64(kernel);
    sampleOut.userTime100ns = fileTimeToUint64(user);
    return true;
}

bool Win32ResourceAdapter::sampleMemoryStatus(MemorySample& sampleOut) {
    MEMORYSTATUSEX mem{};
    mem.dwLength = sizeof(mem);
    if (GlobalMemoryStatusEx(&mem) == 0) {
        return false;
    }
    sampleOut.totalPhysBytes = static_cast<std::uint64_t>(mem.ullTotalPhys);
    sampleOut.availablePhysBytes = static_cast<std::uint64_t>(mem.ullAvailPhys);
    sampleOut.memoryLoadPercent = static_cast<std::uint32_t>(mem.dwMemoryLoad);
    return true;
}

std::uint32_t Win32ResourceAdapter::getLogicalProcessorCount() {
    SYSTEM_INFO sysInfo{};
    GetSystemInfo(&sysInfo);
    return static_cast<std::uint32_t>(sysInfo.dwNumberOfProcessors);
}

std::uint64_t Win32ResourceAdapter::getSystemUptimeSeconds() {
    return static_cast<std::uint64_t>(GetTickCount64() / 1000ULL);
}

} // namespace taskguard

