#ifndef TASKGUARD_PLATFORM_WIN32_PROCESS_ADAPTER_H
#define TASKGUARD_PLATFORM_WIN32_PROCESS_ADAPTER_H

#include "platform/ISystemProcessProvider.h"

namespace taskguard {

/**
 * Native Windows implementation of ISystemProcessProvider using Toolhelp32,
 * PSAPI, and Win32 process control APIs.
 */
class Win32ProcessAdapter final : public ISystemProcessProvider {
public:
    std::vector<ProcessInfo> enumerateProcesses() override;
    std::optional<ProcessInfo> inspectProcess(std::uint32_t pid) override;
    bool isProcessRunning(std::uint32_t pid, std::uint32_t& exitCodeOut) override;
    bool terminateProcess(std::uint32_t pid, std::string& errorOut) override;
    std::optional<std::uint32_t> launchProcess(
        const std::string& executablePath,
        const std::string& arguments,
        std::string& errorOut) override;
    std::uint32_t getCurrentPid() const override;
    std::string getCurrentExecutableDirectory() const override;
};

} // namespace taskguard

#endif // TASKGUARD_PLATFORM_WIN32_PROCESS_ADAPTER_H

