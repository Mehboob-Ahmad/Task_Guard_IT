#include "common/AuditLogger.h"
#include "common/SafeTargetGuard.h"
#include "modules/FaultDetector.h"
#include "modules/RecoveryManager.h"
#include "platform/ISystemProcessProvider.h"
#include "platform/Win32ProcessAdapter.h"

#include <chrono>
#include <filesystem>
#include <iostream>
#include <string>
#include <thread>

void tgAssert(bool condition, const std::string& message, const char* file, int line);
#define TG_ASSERT(cond, msg) tgAssert((cond), (msg), __FILE__, __LINE__)

namespace {

class MockProcessProvider final : public taskguard::ISystemProcessProvider {
public:
    int terminateCalls = 0;
    int launchCalls = 0;
    bool running = true;
    std::uint32_t exitCode = 0;
    std::uint32_t selfPid = 9999;

    std::vector<taskguard::ProcessInfo> enumerateProcesses() override { return {}; }
    std::optional<taskguard::ProcessInfo> inspectProcess(std::uint32_t) override { return std::nullopt; }
    bool isProcessRunning(std::uint32_t, std::uint32_t& exitCodeOut) override {
        exitCodeOut = exitCode;
        return running;
    }
    bool terminateProcess(std::uint32_t, std::string&) override {
        ++terminateCalls;
        return true;
    }
    std::optional<std::uint32_t> launchProcess(const std::string&, const std::string&, std::string&) override {
        ++launchCalls;
        return 4242;
    }
    std::uint32_t getCurrentPid() const override { return selfPid; }
    std::string getCurrentExecutableDirectory() const override { return "."; }
};

} // namespace

void runRecoveryGuardTests() {
    std::cout << "  [Test] SafeTargetGuard + RecoveryManager (TG-05 / TG-06)...\n";

    const std::filesystem::path logPath = std::filesystem::temp_directory_path() / "taskguard_test_rec.log";
    taskguard::AuditLogger logger(logPath.string());
    MockProcessProvider mock;
    taskguard::SafeTargetGuard guard(mock.selfPid);
    taskguard::RecoveryManager recovery(mock, guard, logger);

    // 1. SafeTargetGuard blocks critical OS processes, PID 0/4, and self PID.
    TG_ASSERT(!guard.evaluateTarget(0, "System Idle Process").allowed, "PID 0 must be blocked");
    TG_ASSERT(!guard.evaluateTarget(4, "System").allowed, "PID 4 must be blocked");
    TG_ASSERT(!guard.evaluateTarget(mock.selfPid, "taskguard.exe").allowed, "Self PID must be blocked");
    TG_ASSERT(!guard.evaluateTarget(500, "lsass.exe").allowed, "lsass.exe must be blocked");
    TG_ASSERT(!guard.evaluateTarget(501, "CSRSS.EXE").allowed, "CSRSS.EXE must be blocked case-insensitively");
    TG_ASSERT(guard.evaluateTarget(12345, "taskguard_dummy.exe").allowed, "Dummy worker should be allowed");

    // 2. TG-06: Declined confirmation executes zero disruptive calls.
    taskguard::WatchEntry dummyEntry;
    dummyEntry.pid = 12345;
    dummyEntry.name = "taskguard_dummy.exe";
    dummyEntry.executablePath = "taskguard_dummy.exe";
    dummyEntry.isManagedDummy = true;

    taskguard::FaultReport fault;
    fault.pid = 12345;
    fault.processName = "taskguard_dummy.exe";
    fault.faultType = taskguard::FaultType::MemoryThresholdExceeded;
    fault.recommendedAction = taskguard::RecoveryAction::TerminateAndRestart;

    const auto plan = recovery.buildRecoveryPlan(fault, dummyEntry);
    TG_ASSERT(plan.targetAllowed, "Plan for dummy should be marked allowed");

    const auto declined = recovery.executeRecovery(plan, dummyEntry, false);
    TG_ASSERT(declined.cancelledByUser && !declined.executed, "Declined recovery must not execute");
    TG_ASSERT(mock.terminateCalls == 0 && mock.launchCalls == 0,
              "Declined recovery must perform ZERO terminate/launch calls");

    // 3. Even if user confirms, critical process MUST still be blocked.
    taskguard::FaultReport criticalFault = fault;
    criticalFault.pid = 500;
    criticalFault.processName = "lsass.exe";
    const auto blockedPlan = recovery.buildRecoveryPlan(criticalFault, dummyEntry);
    const auto blockedRes = recovery.executeRecovery(blockedPlan, dummyEntry, true);
    TG_ASSERT(blockedRes.blockedByGuard && !blockedRes.executed,
              "Critical process must remain blocked even with userConfirmed=true");
    TG_ASSERT(mock.terminateCalls == 0, "Blocked process must never be terminated");

    // 4. TG-05: Approved confirmation on allowed target executes terminate + restart.
    const auto approved = recovery.executeRecovery(plan, dummyEntry, true);
    TG_ASSERT(approved.executed && approved.restartedPid == 4242,
              "Approved recovery should execute and return restarted PID");
    TG_ASSERT(mock.terminateCalls == 1 && mock.launchCalls == 1,
              "TerminateAndRestart must invoke terminate once and launch once");

    // 5. Live integration test using real Win32ProcessAdapter + taskguard_dummy.exe.
    taskguard::Win32ProcessAdapter win32;
    taskguard::SafeTargetGuard liveGuard(win32.getCurrentPid());
    taskguard::FaultDetector liveDetector(win32, logger);
    taskguard::RecoveryManager liveRecovery(win32, liveGuard, logger);

    const std::filesystem::path dummyExe =
        std::filesystem::path(win32.getCurrentExecutableDirectory()) / "taskguard_dummy.exe";
    if (std::filesystem::exists(dummyExe)) {
        std::string err;
        const auto pid = liveDetector.launchControlledDummy("crash", 0, 16, 50, 5, err);
        TG_ASSERT(pid.has_value(), "Launching real taskguard_dummy.exe should succeed: " + err);
        if (pid.has_value()) {
            std::this_thread::sleep_for(std::chrono::milliseconds(1000));
            const auto faults = liveDetector.scanWatchlist();
            TG_ASSERT(!faults.empty(), "Crashed dummy process should be detected as a fault");
            if (!faults.empty()) {
                const auto entryOpt = liveDetector.getWatchEntry(*pid);
                TG_ASSERT(entryOpt.has_value(), "Watch entry for dummy should exist");
                const auto livePlan = liveRecovery.buildRecoveryPlan(faults.front(), *entryOpt);
                const auto liveRes = liveRecovery.executeRecovery(livePlan, *entryOpt, true);
                TG_ASSERT(liveRes.executed && liveRes.restartedPid != 0,
                          "Live recovery should restart dummy cleanly");
                if (liveRes.restartedPid != 0) {
                    std::string cleanErr;
                    win32.terminateProcess(liveRes.restartedPid, cleanErr);
                }
            }
        }
    }

    std::error_code ec;
    std::filesystem::remove(logPath, ec);
}

