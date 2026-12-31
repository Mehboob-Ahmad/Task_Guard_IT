#include "common/AuditLogger.h"
#include "common/SafeTargetGuard.h"
#include "common/StringUtils.h"
#include "controller/TaskGuardController.h"
#include "modules/DeadlockAnalyzer.h"
#include "modules/FaultDetector.h"
#include "modules/FileIntegrityMonitor.h"
#include "modules/ProcessMonitor.h"
#include "modules/RecoveryManager.h"
#include "modules/ResourceMonitor.h"
#include "modules/TaskScheduler.h"
#include "platform/Win32CryptoAdapter.h"
#include "platform/Win32ProcessAdapter.h"
#include "platform/Win32ResourceAdapter.h"

#include <atomic>
#include <chrono>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <string>
#include <thread>
#include <vector>

void tgAssert(bool condition, const std::string& message, const char* file, int line);
#define TG_ASSERT(cond, msg) tgAssert((cond), (msg), __FILE__, __LINE__)

void runIntegrationAndEdgeTests() {
    std::cout << "  [Test] Integration & Edge Cases (TG-01..TG-07, EDGE-02..EDGE-06, INT-01)...\n";

    taskguard::Win32ProcessAdapter procAdapter;
    taskguard::Win32ResourceAdapter resAdapter;
    taskguard::Win32CryptoAdapter cryptoAdapter;

    const std::filesystem::path tempDir = std::filesystem::temp_directory_path() / "taskguard_integration_tmp";
    std::error_code ec;
    std::filesystem::remove_all(tempDir, ec);
    std::filesystem::create_directories(tempDir, ec);

    const std::filesystem::path logFile = tempDir / "integration_audit.log";
    const std::filesystem::path dbFile = tempDir / "integration_baselines.db";
    taskguard::AuditLogger logger(logFile.string());

    // ------------------------------------------------------------------------
    // TG-01 + EDGE-03: Process Monitoring & Inaccessible / Missing Processes
    // ------------------------------------------------------------------------
    {
        taskguard::ProcessMonitor pm(procAdapter);
        const auto list = pm.refresh();
        TG_ASSERT(list.size() > 10, "TG-01: ProcessMonitor should enumerate >10 live processes");

        const auto selfPid = procAdapter.getCurrentPid();
        const auto selfInfo = pm.inspectPid(selfPid);
        TG_ASSERT(selfInfo.has_value() && selfInfo->memoryAccessible && selfInfo->workingSetBytes > 0,
                  "TG-01: Self PID should be inspectable with accessible working-set memory");

        const auto matches = pm.filterByName("taskguard_tests");
        TG_ASSERT(!matches.empty(), "TG-01: Search filter should find running taskguard_tests process");

        const auto sysInfo = pm.inspectPid(4);
        TG_ASSERT(sysInfo.has_value() && sysInfo->accessDenied,
                  "EDGE-03: PID 4 (System) should report accessDenied=true without throwing");

        const auto missingInfo = pm.inspectPid(99999999U);
        TG_ASSERT(!missingInfo.has_value(),
                  "EDGE-03: Non-existent PID 99999999 should return std::nullopt");

        std::cout << "    - TG-01/EDGE-03 observed: " << list.size()
                  << " processes, self PID=" << selfPid
                  << " (" << taskguard::StringUtils::formatBytes(selfInfo ? selfInfo->workingSetBytes : 0) << ")\n";
    }

    // ------------------------------------------------------------------------
    // TG-02: CPU and Memory Resource Monitoring
    // ------------------------------------------------------------------------
    {
        taskguard::ResourceMonitor rm(resAdapter);
        const auto snap = rm.takeSnapshot();
        TG_ASSERT(snap.cpuUsagePercent >= 0.0 && snap.cpuUsagePercent <= 100.0,
                  "TG-02: CPU % must be within [0, 100]");
        TG_ASSERT(snap.totalRamBytes > 0, "TG-02: Total RAM must be > 0");
        TG_ASSERT(snap.availableRamBytes <= snap.totalRamBytes,
                  "TG-02: Available RAM must not exceed Total RAM");
        TG_ASSERT(snap.usedRamBytes == (snap.totalRamBytes - snap.availableRamBytes),
                  "TG-02: Used RAM must equal Total - Available");
        TG_ASSERT(snap.logicalCores >= 1, "TG-02: Logical processor count must be >= 1");
        TG_ASSERT(snap.uptimeSeconds > 0, "TG-02: System uptime must be > 0");

        std::cout << "    - TG-02 observed: CPU=" << snap.cpuUsagePercent << "%, RAM="
                  << snap.ramLoadPercent << "% (" << taskguard::StringUtils::formatBytes(snap.availableRamBytes)
                  << " free / " << taskguard::StringUtils::formatBytes(snap.totalRamBytes)
                  << "), cores=" << snap.logicalCores << ", uptime="
                  << taskguard::StringUtils::formatDuration(snap.uptimeSeconds) << '\n';
    }

    // ------------------------------------------------------------------------
    // TG-03 + EDGE-06: Repeated Task Creation and Cancellation
    // ------------------------------------------------------------------------
    {
        taskguard::TaskScheduler scheduler;
        scheduler.start();

        std::atomic<int> immediateRuns{0};
        std::atomic<int> cancelledRuns{0};
        std::vector<std::uint64_t> delayedIds;

        for (int i = 0; i < 6; ++i) {
            taskguard::TaskCreateRequest delayedReq;
            delayedReq.name = "Delayed_" + std::to_string(i);
            delayedReq.delaySeconds = 30;
            delayedReq.repeatIntervalSeconds = 0;
            delayedIds.push_back(scheduler.scheduleTask(delayedReq, [&](const taskguard::ScheduledTask&) {
                cancelledRuns.fetch_add(1);
                return std::pair<bool, std::string>{true, "Should not run"};
            }));

            taskguard::TaskCreateRequest immReq;
            immReq.name = "Immediate_" + std::to_string(i);
            immReq.delaySeconds = 0;
            immReq.repeatIntervalSeconds = 0;
            scheduler.scheduleTask(immReq, [&](const taskguard::ScheduledTask&) {
                immediateRuns.fetch_add(1);
                return std::pair<bool, std::string>{true, "OK"};
            });
        }

        // Cancel all 6 delayed tasks immediately.
        int cancelSuccessCount = 0;
        for (const auto id : delayedIds) {
            if (scheduler.cancelTask(id)) {
                ++cancelSuccessCount;
            }
        }
        TG_ASSERT(cancelSuccessCount == 6, "EDGE-06: All 6 delayed tasks should cancel cleanly");

        std::this_thread::sleep_for(std::chrono::milliseconds(500));
        TG_ASSERT(immediateRuns.load() == 6, "EDGE-06: All 6 immediate tasks should complete");
        TG_ASSERT(cancelledRuns.load() == 0, "EDGE-06: Cancelled tasks must never execute");

        // Verify double-cancel returns false.
        TG_ASSERT(!scheduler.cancelTask(delayedIds.front()),
                  "EDGE-06: Cancelling an already-cancelled task should return false");

        const auto tasks = scheduler.getTasks();
        int completedCount = 0;
        int cancelledStatusCount = 0;
        for (const auto& t : tasks) {
            if (t.status == taskguard::TaskStatus::Completed && t.runCount == 1) ++completedCount;
            if (t.status == taskguard::TaskStatus::Cancelled && t.runCount == 0) ++cancelledStatusCount;
        }
        TG_ASSERT(completedCount == 6, "EDGE-06: Expected 6 Completed tasks");
        TG_ASSERT(cancelledStatusCount == 6, "EDGE-06: Expected 6 Cancelled tasks");

        const std::size_t cleared = scheduler.clearFinishedTasks();
        TG_ASSERT(cleared == 12, "EDGE-06: Clearing finished tasks should remove all 12");
        scheduler.stop();

        std::cout << "    - EDGE-06 observed: 6 immediate COMPLETED, 6 delayed CANCELLED, 12 cleared\n";
    }

    // ------------------------------------------------------------------------
    // TG-04 + EDGE-02: Missing File Handling & Modification Detection
    // ------------------------------------------------------------------------
    {
        taskguard::FileIntegrityMonitor fim(cryptoAdapter, logger, dbFile.string());
        std::string err;
        const std::filesystem::path nonexistent = tempDir / "does_not_exist.txt";
        const auto badRec = fim.registerBaseline(nonexistent.string(), err);
        TG_ASSERT(!badRec.has_value() && !err.empty(),
                  "EDGE-02: Registering missing file should fail gracefully with error message");

        const auto badVerify = fim.verifyFile(nonexistent.string());
        TG_ASSERT(badVerify.status == taskguard::IntegrityStatus::ReadError,
                  "EDGE-02: Verifying unregistered missing file should return ReadError");

        const std::filesystem::path testFile = tempDir / "watched_config.ini";
        {
            std::ofstream out{testFile, std::ios::binary};
            out << "mode=secure\n";
        }

        const auto rec = fim.registerBaseline(testFile.string(), err);
        TG_ASSERT(rec.has_value(), "TG-04: Baseline registration should succeed");
        const auto intact = fim.verifyFile(testFile.string());
        TG_ASSERT(intact.status == taskguard::IntegrityStatus::Intact, "TG-04: Initial check must be INTACT");

        {
            std::ofstream out{testFile, std::ios::binary | std::ios::trunc};
            out << "mode=compromised\n";
        }
        const auto modified = fim.verifyFile(testFile.string());
        TG_ASSERT(modified.status == taskguard::IntegrityStatus::Modified,
                  "TG-04: Modified file must be detected as MODIFIED");
        TG_ASSERT(modified.baselineSha256 != modified.currentSha256,
                  "TG-04: Baseline and current SHA-256 must differ");

        std::filesystem::remove(testFile, ec);
        const auto missing = fim.verifyFile(testFile.string());
        TG_ASSERT(missing.status == taskguard::IntegrityStatus::Missing,
                  "TG-04/EDGE-02: Deleted tracked file must be detected as MISSING");
        fim.removeBaseline(testFile.string());

        std::cout << "    - TG-04/EDGE-02 observed: baseline="
                  << (rec ? rec->baselineSha256.substr(0, 12) : "none")
                  << "... -> modified=" << modified.currentSha256.substr(0, 12) << "... -> MISSING\n";
    }

    // ------------------------------------------------------------------------
    // EDGE-05: Invalid Resource-Allocation Inputs (Banker's Algorithm)
    // ------------------------------------------------------------------------
    {
        taskguard::DeadlockAnalyzer da;
        std::string err;

        // Empty 0x0 state
        taskguard::BankerState empty;
        TG_ASSERT(!da.validateState(empty, err), "EDGE-05: 0x0 state must fail validation");

        // Negative available
        const auto presets = da.getPresets();
        auto negAvail = presets[0].state;
        negAvail.available[0] = -1;
        TG_ASSERT(!da.validateState(negAvail, err), "EDGE-05: Negative available must fail");

        // Negative allocation cell
        auto negCell = presets[0].state;
        negCell.allocation[0][0] = -2;
        TG_ASSERT(!da.validateState(negCell, err), "EDGE-05: Negative matrix cell must fail");

        // Dimension mismatch
        auto badDim = presets[0].state;
        badDim.max[0].pop_back();
        TG_ASSERT(!da.validateState(badDim, err), "EDGE-05: Dimension mismatch must fail");

        // Process index out of range
        const auto oor = da.simulateResourceRequest(presets[0].state, 99, {0, 0, 0});
        TG_ASSERT(!oor.validRequest && !oor.granted, "EDGE-05: Out-of-range process index must fail");

        // Negative request
        const auto negReq = da.simulateResourceRequest(presets[0].state, 0, {-1, 0, 0});
        TG_ASSERT(!negReq.validRequest && !negReq.granted, "EDGE-05: Negative request must fail");

        // Request exceeding Available (but <= Need) -> WAIT (validRequest=true, granted=false)
        const auto waitReq = da.simulateResourceRequest(presets[0].state, 0, {4, 0, 0});
        TG_ASSERT(waitReq.validRequest && !waitReq.granted,
                  "EDGE-05: Request > Available (<= Need) should return WAIT (not granted)");

        std::cout << "    - EDGE-05 observed: all 7 invalid/WAIT Banker's cases handled cleanly\n";
    }

    // ------------------------------------------------------------------------
    // EDGE-04 + TG-05 + TG-06 Live: Exit During Monitoring, HighMem, Hang
    // ------------------------------------------------------------------------
    const std::filesystem::path dummyExe =
        std::filesystem::path(procAdapter.getCurrentExecutableDirectory()) / "taskguard_dummy.exe";
    if (std::filesystem::exists(dummyExe)) {
        taskguard::SafeTargetGuard guard(procAdapter.getCurrentPid());
        taskguard::FaultDetector fd(procAdapter, logger);
        taskguard::RecoveryManager rm(procAdapter, guard, logger);
        std::string err;

        // A) Process exit during monitoring (starts alive, crashes after 1s)
        const auto crashPid = fd.launchControlledDummy("crash", 1, 16, 100, 10, err);
        TG_ASSERT(crashPid.has_value(), "EDGE-04: Launch crashing dummy should succeed: " + err);
        if (crashPid.has_value()) {
            std::uint32_t exitCode = 0;
            const bool aliveInitially = procAdapter.isProcessRunning(*crashPid, exitCode);
            TG_ASSERT(aliveInitially, "EDGE-04: Dummy should be alive right after launch");
            const auto aliveInfo = procAdapter.inspectProcess(*crashPid);
            TG_ASSERT(aliveInfo.has_value(), "EDGE-04: inspectProcess should succeed while alive");

            // Wait for crash (~1s -> give 2.2s headroom)
            std::this_thread::sleep_for(std::chrono::milliseconds(2200));
            const auto faults = fd.scanWatchlist();
            bool foundExit = false;
            for (const auto& f : faults) {
                if (f.pid == *crashPid && f.faultType == taskguard::FaultType::UnexpectedExit) {
                    foundExit = true;
                }
            }
            TG_ASSERT(foundExit, "EDGE-04: Process exiting during monitoring must be detected as UnexpectedExit");
            fd.removeWatchEntry(*crashPid);
            std::cout << "    - EDGE-04 observed: PID " << *crashPid << " alive -> exited -> detected\n";
        }

        // B) Live HighMem + TG-06 Declined (stays running) + TG-05 Approved (terminates & restarts)
        const auto memPid = fd.launchControlledDummy("highmem", 0, 48, 20, 10, err);
        TG_ASSERT(memPid.has_value(), "TG-05/TG-06: Launch highmem dummy should succeed: " + err);
        if (memPid.has_value()) {
            std::this_thread::sleep_for(std::chrono::milliseconds(800));
            const auto memFaults = fd.scanWatchlist();
            TG_ASSERT(!memFaults.empty() &&
                          memFaults.front().faultType == taskguard::FaultType::MemoryThresholdExceeded,
                      "TG-05: HighMem dummy (48MB vs 20MB limit) must trigger MemoryThresholdExceeded");
            if (!memFaults.empty()) {
                const auto entryOpt = fd.getWatchEntry(*memPid);
                TG_ASSERT(entryOpt.has_value(), "Watch entry must exist for highmem dummy");
                const auto plan = rm.buildRecoveryPlan(memFaults.front(), *entryOpt);

                // TG-06: Decline -> process MUST remain alive
                const auto declined = rm.executeRecovery(plan, *entryOpt, false);
                std::uint32_t exitCode = 0;
                TG_ASSERT(declined.cancelledByUser && !declined.executed,
                          "TG-06: Declined recovery must set cancelledByUser=true");
                TG_ASSERT(procAdapter.isProcessRunning(*memPid, exitCode),
                          "TG-06: Live highmem dummy MUST STILL BE RUNNING after decline");

                // TG-05: Approve -> old PID terminated, replacement PID running
                const auto approved = rm.executeRecovery(plan, *entryOpt, true);
                TG_ASSERT(approved.executed && approved.restartedPid != 0,
                          "TG-05: Approved recovery must execute and return new PID");
                std::this_thread::sleep_for(std::chrono::milliseconds(300));
                TG_ASSERT(!procAdapter.isProcessRunning(*memPid, exitCode),
                          "TG-05: Old highmem dummy PID must be terminated");
                TG_ASSERT(procAdapter.isProcessRunning(approved.restartedPid, exitCode),
                          "TG-05: Replacement dummy PID must be running");

                std::string cleanErr;
                procAdapter.terminateProcess(approved.restartedPid, cleanErr);
                fd.removeWatchEntry(*memPid);
                std::cout << "    - TG-06/TG-05 live observed: PID " << *memPid
                          << " declined (kept alive) -> approved -> restarted PID "
                          << approved.restartedPid << " (cleaned up)\n";
            } else {
                std::string cleanErr;
                procAdapter.terminateProcess(*memPid, cleanErr);
                fd.removeWatchEntry(*memPid);
            }
        }

        // C) Live Hang (heartbeat timeout, including path with spaces!)
        const auto hangPid = fd.launchControlledDummy("hang", 0, 16, 100, 1, err);
        TG_ASSERT(hangPid.has_value(), "Hang dummy launch should succeed: " + err);
        if (hangPid.has_value()) {
            std::this_thread::sleep_for(std::chrono::milliseconds(2600));
            const auto hangFaults = fd.scanWatchlist();
            bool foundHang = false;
            for (const auto& f : hangFaults) {
                if (f.pid == *hangPid && f.faultType == taskguard::FaultType::HeartbeatTimeout) {
                    foundHang = true;
                }
            }
            TG_ASSERT(foundHang, "Hung dummy with stale heartbeat must trigger HeartbeatTimeout");
            std::string cleanErr;
            procAdapter.terminateProcess(*hangPid, cleanErr);
            fd.removeWatchEntry(*hangPid);
            std::cout << "    - HeartbeatTimeout observed: PID " << *hangPid << " detected & cleaned up\n";
        }
    }

    // ------------------------------------------------------------------------
    // INT-01: Full Cross-Module Integration via TaskGuardController
    // ------------------------------------------------------------------------
    {
        taskguard::SafeTargetGuard guard(procAdapter.getCurrentPid());
        taskguard::ProcessMonitor pm(procAdapter);
        taskguard::ResourceMonitor rm(resAdapter);
        taskguard::TaskScheduler scheduler;
        taskguard::FileIntegrityMonitor fim(cryptoAdapter, logger, dbFile.string());
        taskguard::FaultDetector fd(procAdapter, logger);
        taskguard::RecoveryManager rec(procAdapter, guard, logger);
        taskguard::DeadlockAnalyzer da;
        scheduler.start();

        taskguard::TaskGuardController controller(
            logger, pm, rm, scheduler, fim, fd, rec, da);

        // Prepare modified file for FileIntegrityCheck task
        const std::filesystem::path intFile = tempDir / "int_watched.txt";
        {
            std::ofstream out{intFile, std::ios::binary};
            out << "initial";
        }
        std::string err;
        controller.registerIntegrityBaseline(intFile.string(), err);
        {
            std::ofstream out{intFile, std::ios::binary | std::ios::trunc};
            out << "tampered";
        }

        // Prepare crashed dummy for FaultWatchdogSweep task
        std::optional<std::uint32_t> intDummy;
        if (std::filesystem::exists(dummyExe)) {
            intDummy = controller.launchDummyWorker("crash", 0, 16, 100, 10, err);
            std::this_thread::sleep_for(std::chrono::milliseconds(900));
        }

        // Schedule all 4 cross-module action types at delay=0
        controller.scheduleTask({"IntRes", taskguard::TaskActionType::ResourceSnapshot, "", 0, 0});
        controller.scheduleTask({"IntProc", taskguard::TaskActionType::ProcessCountCheck, "", 0, 0});
        controller.scheduleTask({"IntFim", taskguard::TaskActionType::FileIntegrityCheck, "", 0, 0});
        controller.scheduleTask({"IntFault", taskguard::TaskActionType::FaultWatchdogSweep, "", 0, 0});

        std::this_thread::sleep_for(std::chrono::milliseconds(1500));
        const auto tasks = controller.getScheduledTasks();
        TG_ASSERT(tasks.size() == 4, "INT-01: All 4 cross-module tasks should be tracked");

        bool fimFlagged = false;
        bool faultFlagged = false;
        bool resRan = false;
        bool procRan = false;
        for (const auto& t : tasks) {
            TG_ASSERT(t.runCount == 1, "INT-01: Task '" + t.name + "' must execute once");
            if (t.name == "IntRes" && t.status == taskguard::TaskStatus::Completed &&
                t.lastResult.find("CPU=") != std::string::npos) {
                resRan = true;
            }
            if (t.name == "IntProc" && t.status == taskguard::TaskStatus::Completed &&
                t.lastResult.find("Active processes:") != std::string::npos) {
                procRan = true;
            }
            if (t.name == "IntFim" && t.status == taskguard::TaskStatus::Failed &&
                t.lastResult.find("modified=1") != std::string::npos) {
                fimFlagged = true;
            }
            if (t.name == "IntFault" && intDummy.has_value() &&
                t.status == taskguard::TaskStatus::Failed &&
                t.lastResult.find("1 fault(s) detected") != std::string::npos) {
                faultFlagged = true;
            }
        }
        TG_ASSERT(resRan, "INT-01: Scheduled ResourceSnapshot must report CPU & RAM");
        TG_ASSERT(procRan, "INT-01: Scheduled ProcessCountCheck must report active processes");
        TG_ASSERT(fimFlagged, "INT-01: Scheduled FileIntegrityCheck must detect modified=1");
        if (intDummy.has_value()) {
            TG_ASSERT(faultFlagged, "INT-01: Scheduled FaultWatchdogSweep must detect 1 fault");
        }

        const auto recentLogs = controller.getRecentAuditLogs(50);
        TG_ASSERT(recentLogs.size() >= 6, "INT-01: AuditLogger must record cross-module events");

        scheduler.stop();
        if (intDummy.has_value()) {
            std::string cleanErr;
            procAdapter.terminateProcess(*intDummy, cleanErr);
        }
        std::cout << "    - INT-01 observed: all 4 cross-module scheduled tasks executed; "
                  << recentLogs.size() << " audit entries recorded\n";
    }

    std::filesystem::remove_all(tempDir, ec);
}

