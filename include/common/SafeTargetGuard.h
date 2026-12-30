#ifndef TASKGUARD_COMMON_SAFE_TARGET_GUARD_H
#define TASKGUARD_COMMON_SAFE_TARGET_GUARD_H

#include "common/Models.h"

#include <cstdint>
#include <string>

namespace taskguard {

/**
 * Safety guard preventing disruptive recovery actions against critical Windows
 * OS processes, PID 0/4, or TASKGUARD IT's own process.
 */
class SafeTargetGuard {
public:
    explicit SafeTargetGuard(std::uint32_t selfPid);

    SafetyCheckResult evaluateTarget(std::uint32_t pid,
                                     const std::string& processName) const;

    bool isCriticalProcessName(const std::string& processName) const;

private:
    std::uint32_t selfPid_;
};

} // namespace taskguard

#endif // TASKGUARD_COMMON_SAFE_TARGET_GUARD_H

