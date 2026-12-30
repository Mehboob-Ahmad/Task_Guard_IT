#ifndef TASKGUARD_PLATFORM_ISYSTEM_PROCESS_PROVIDER_H
#define TASKGUARD_PLATFORM_ISYSTEM_PROCESS_PROVIDER_H

#include "common/Models.h"

#include <cstdint>
#include <optional>
#include <string>
#include <vector>

namespace taskguard {

/**
 * Abstract operating-system interface for process enumeration, inspection,
 * controlled launch, liveness checks, and termination.
 */
class ISystemProcessProvider {
public:
    virtual ~ISystemProcessProvider() = default;

    virtual std::vector<ProcessInfo> enumerateProcesses() = 0;
    virtual std::optional<ProcessInfo> inspectProcess(std::uint32_t pid) = 0;
    virtual bool isProcessRunning(std::uint32_t pid, std::uint32_t& exitCodeOut) = 0;
    virtual bool terminateProcess(std::uint32_t pid, std::string& errorOut) = 0;
    virtual std::optional<std::uint32_t> launchProcess(
        const std::string& executablePath,
        const std::string& arguments,
        std::string& errorOut) = 0;
    virtual std::uint32_t getCurrentPid() const = 0;
    virtual std::string getCurrentExecutableDirectory() const = 0;
};

} // namespace taskguard

#endif // TASKGUARD_PLATFORM_ISYSTEM_PROCESS_PROVIDER_H

