#ifndef TASKGUARD_MODULES_RECOVERY_MANAGER_H
#define TASKGUARD_MODULES_RECOVERY_MANAGER_H

#include "common/AuditLogger.h"
#include "common/Models.h"
#include "common/SafeTargetGuard.h"
#include "platform/ISystemProcessProvider.h"

namespace taskguard {

/**
 * Confirmation-gated recovery orchestrator. Enforces BOTH:
 *   1. SafeTargetGuard denylist + self-PID protection.
 *   2. Explicit userConfirmed == true before any disruptive OS call.
 */
class RecoveryManager {
public:
    RecoveryManager(ISystemProcessProvider& processProvider,
                    SafeTargetGuard& targetGuard,
                    AuditLogger& auditLogger);

    RecoveryPlan buildRecoveryPlan(const FaultReport& fault,
                                   const WatchEntry& entry) const;

    RecoveryResult executeRecovery(const RecoveryPlan& plan,
                                   const WatchEntry& entry,
                                   bool userConfirmed);

private:
    ISystemProcessProvider& processProvider_;
    SafeTargetGuard& targetGuard_;
    AuditLogger& auditLogger_;
};

} // namespace taskguard

#endif // TASKGUARD_MODULES_RECOVERY_MANAGER_H

