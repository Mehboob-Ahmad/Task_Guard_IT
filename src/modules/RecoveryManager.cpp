#include "modules/RecoveryManager.h"
#include "common/StringUtils.h"

namespace taskguard {

RecoveryManager::RecoveryManager(ISystemProcessProvider& processProvider,
                                 SafeTargetGuard& targetGuard,
                                 AuditLogger& auditLogger)
    : processProvider_(processProvider),
      targetGuard_(targetGuard),
      auditLogger_(auditLogger) {}

RecoveryPlan RecoveryManager::buildRecoveryPlan(const FaultReport& fault,
                                                const WatchEntry& entry) const {
    RecoveryPlan plan;
    plan.fault = fault;
    plan.proposedAction = fault.recommendedAction;

    const auto guardCheck = targetGuard_.evaluateTarget(fault.pid, fault.processName);
    plan.targetAllowed = guardCheck.allowed;
    plan.guardReason = guardCheck.reason;

    if (!plan.targetAllowed) {
        plan.riskExplanation = "Recovery blocked: protected OS process or TASKGUARD IT self PID.";
    } else if (plan.proposedAction == RecoveryAction::Terminate) {
        plan.riskExplanation = "Terminating the process may discard unsaved state inside that process.";
    } else if (plan.proposedAction == RecoveryAction::TerminateAndRestart) {
        plan.riskExplanation = "Terminates the faulty instance and launches a fresh instance" +
                               std::string(entry.isManagedDummy ? " in healthy normal mode." : ".");
    } else if (plan.proposedAction == RecoveryAction::Restart) {
        plan.riskExplanation = "Launches a replacement instance" +
                               std::string(entry.isManagedDummy ? " in healthy normal mode." : ".");
    } else {
        plan.riskExplanation = "Manual inspection recommended; no executable path recorded for restart.";
    }
    return plan;
}

RecoveryResult RecoveryManager::executeRecovery(const RecoveryPlan& plan,
                                                const WatchEntry& entry,
                                                bool userConfirmed) {
    RecoveryResult result;

    if (plan.proposedAction == RecoveryAction::None) {
        result.message = "No automated recovery action configured; inspect manually.";
        return result;
    }

    // Gate 1: Explicit user confirmation (TG-06)
    if (!userConfirmed) {
        result.cancelledByUser = true;
        result.message = "Recovery declined by user. No disruptive action was executed.";
        auditLogger_.info("RecoveryManager",
                          "RECOVERY_DECLINED for PID " + std::to_string(plan.fault.pid) +
                              " ('" + plan.fault.processName + "'), action=" +
                              StringUtils::recoveryActionToString(plan.proposedAction));
        return result;
    }

    // Gate 2: Re-verify SafeTargetGuard independently before any OS call
    const auto guardCheck = targetGuard_.evaluateTarget(plan.fault.pid, plan.fault.processName);
    if (!guardCheck.allowed) {
        result.blockedByGuard = true;
        result.message = "RECOVERY BLOCKED by SafeTargetGuard: " + guardCheck.reason;
        auditLogger_.warn("RecoveryManager",
                          "RECOVERY_BLOCKED for PID " + std::to_string(plan.fault.pid) +
                              " ('" + plan.fault.processName + "'): " + guardCheck.reason);
        return result;
    }

    std::string error;
    if (plan.proposedAction == RecoveryAction::Terminate ||
        plan.proposedAction == RecoveryAction::TerminateAndRestart) {
        if (!processProvider_.terminateProcess(plan.fault.pid, error)) {
            result.message = "Failed to terminate PID " + std::to_string(plan.fault.pid) + ": " + error;
            auditLogger_.error("RecoveryManager", result.message);
            return result;
        }
    }

    if (plan.proposedAction == RecoveryAction::Restart ||
        plan.proposedAction == RecoveryAction::TerminateAndRestart) {
        if (entry.executablePath.empty()) {
            result.executed = (plan.proposedAction == RecoveryAction::TerminateAndRestart);
            result.message = "Original process terminated, but no executable path is available to restart.";
            auditLogger_.warn("RecoveryManager", result.message);
            return result;
        }
        const std::string& args = !entry.recoveryArgs.empty() ? entry.recoveryArgs : entry.launchArgs;
        const auto newPid = processProvider_.launchProcess(entry.executablePath, args, error);
        if (!newPid.has_value()) {
            result.message = "Restart failed: " + error;
            auditLogger_.error("RecoveryManager", result.message);
            return result;
        }
        result.restartedPid = *newPid;
        result.executed = true;
        result.message = "Recovery APPROVED & EXECUTED (" +
                         StringUtils::recoveryActionToString(plan.proposedAction) +
                         "). Replacement PID: " + std::to_string(*newPid) + ".";
    } else {
        result.executed = true;
        result.message = "Recovery APPROVED & EXECUTED: Terminated PID " +
                         std::to_string(plan.fault.pid) + ".";
    }

    auditLogger_.info("RecoveryManager",
                      "RECOVERY_APPROVED_EXECUTED for '" + plan.fault.processName +
                          "' (old PID " + std::to_string(plan.fault.pid) + "): " + result.message);
    return result;
}

} // namespace taskguard

