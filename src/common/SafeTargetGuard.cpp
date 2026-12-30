#include "common/SafeTargetGuard.h"
#include "common/StringUtils.h"

#include <array>
#include <filesystem>

namespace taskguard {

namespace {

constexpr std::array<const char*, 15> kProtectedNames = {
    "system",
    "system idle process",
    "registry",
    "memory compression",
    "smss.exe",
    "csrss.exe",
    "wininit.exe",
    "services.exe",
    "lsass.exe",
    "winlogon.exe",
    "svchost.exe",
    "dwm.exe",
    "explorer.exe",
    "fontdrvhost.exe",
    "taskmgr.exe"
};

} // namespace

SafeTargetGuard::SafeTargetGuard(std::uint32_t selfPid)
    : selfPid_(selfPid) {}

bool SafeTargetGuard::isCriticalProcessName(const std::string& processName) const {
    const std::string baseName =
        StringUtils::toLower(StringUtils::trim(std::filesystem::path(processName).filename().string()));
    if (baseName.empty()) {
        return false;
    }
    for (const char* protectedName : kProtectedNames) {
        if (baseName == protectedName) {
            return true;
        }
    }
    return false;
}

SafetyCheckResult SafeTargetGuard::evaluateTarget(std::uint32_t pid,
                                                  const std::string& processName) const {
    if (pid == 0 || pid == 4) {
        return {false, "PID " + std::to_string(pid) + " is a protected Windows kernel/system process."};
    }
    if (pid == selfPid_) {
        return {false, "Target PID matches TASKGUARD IT's own running process."};
    }
    if (isCriticalProcessName(processName)) {
        return {false, "Process '" + processName + "' is on the critical OS protection denylist."};
    }
    return {true, "Target passed SafeTargetGuard checks (user confirmation still required)."};
}

} // namespace taskguard

