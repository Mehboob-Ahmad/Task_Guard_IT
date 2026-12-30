#include "presentation/ConsoleUI.h"
#include "common/StringUtils.h"

#include <chrono>
#include <iomanip>
#include <iostream>
#include <sstream>
#include <stdexcept>
#include <thread>

namespace taskguard {

ConsoleUI::ConsoleUI(TaskGuardController& controller, TableFormatter& formatter)
    : controller_(controller), formatter_(formatter) {}

void ConsoleUI::run() {
    formatter_.enableConsoleFeatures();
    controller_.logSessionEvent("TASKGUARD IT interactive console started.");

    bool running = true;
    while (running) {
        formatter_.printBanner();
        showMainMenu();

        const std::string raw = promptLine("Select an option [0-7]: ");
        if (!std::cin && raw.empty()) {
            break;
        }

        int choice = -1;
        try {
            const std::string trimmed = StringUtils::trim(raw);
            if (trimmed.empty()) {
                std::cout << formatter_.badgeWarn("INPUT") << " Please enter a menu number.\n";
                continue;
            }
            std::size_t pos = 0;
            choice = std::stoi(trimmed, &pos);
            if (pos != trimmed.size()) {
                throw std::invalid_argument("trailing characters");
            }
        } catch (const std::exception&) {
            std::cout << formatter_.badgeError("INVALID")
                      << " Unrecognized input. Enter a number from 0 to 7.\n";
            continue;
        }

        try {
            switch (choice) {
                case 1:
                    handleProcessMonitoring();
                    break;
                case 2:
                    handleResourceMonitoring();
                    break;
                case 3:
                    handleTaskScheduling();
                    break;
                case 4:
                    handleFileIntegrity();
                    break;
                case 5:
                    handleFaultDetectionAndRecovery();
                    break;
                case 6:
                    handleDeadlockManagement();
                    break;
                case 7:
                    showAuditLogs();
                    break;
                case 0:
                    running = false;
                    break;
                default:
                    std::cout << formatter_.badgeError("INVALID")
                              << " Choice out of range. Enter a number from 0 to 7.\n";
                    break;
            }
        } catch (const std::exception& ex) {
            std::cout << formatter_.badgeError("ERROR")
                      << " Operation failed safely: " << ex.what() << '\n';
        }
    }

    controller_.logSessionEvent("TASKGUARD IT exited cleanly.");
    std::cout << '\n' << formatter_.colorize("Exiting TASKGUARD IT. Goodbye!", Color::Cyan) << '\n';
}

void ConsoleUI::showMainMenu() const {
    std::cout << '\n';
    std::cout << "  [1] Process Monitoring\n";
    std::cout << "  [2] CPU & Memory Resource Monitoring\n";
    std::cout << "  [3] In-Application Task Scheduling\n";
    std::cout << "  [4] SHA-256 File Integrity Monitoring\n";
    std::cout << "  [5] Fault Detection & Controlled Recovery\n";
    std::cout << "  [6] Deadlock & Resource Management (Banker's Algorithm)\n";
    std::cout << "  [7] View Recent Audit Log\n";
    std::cout << "  [0] Exit\n";
    formatter_.printDivider(88, '-');
}

void ConsoleUI::handleProcessMonitoring() {
    bool inMenu = true;
    while (inMenu && std::cin) {
        formatter_.printSectionHeader("Module 1: Process Monitoring (TG-01)");
        std::cout << "  [1] Refresh & List Running Processes (sorted by Memory)\n";
        std::cout << "  [2] List Processes Sorted by PID\n";
        std::cout << "  [3] List Processes Sorted by Name\n";
        std::cout << "  [4] Search Process by Name or PID\n";
        std::cout << "  [5] Inspect Detailed Process Info by PID\n";
        std::cout << "  [0] Back to Main Menu\n";
        formatter_.printDivider(88, '-');

        const auto opt = promptInt("Select option [0-5]: ", 0, 5);
        if (!opt.has_value()) {
            continue;
        }

        switch (*opt) {
            case 1: {
                controller_.refreshProcesses();
                const auto procs = controller_.listProcesses(ProcessSortBy::MemoryDesc);
                displayProcessTable(procs, 35);
                pause();
                break;
            }
            case 2: {
                controller_.refreshProcesses();
                const auto procs = controller_.listProcesses(ProcessSortBy::PidAsc);
                displayProcessTable(procs, 35);
                pause();
                break;
            }
            case 3: {
                controller_.refreshProcesses();
                const auto procs = controller_.listProcesses(ProcessSortBy::NameAsc);
                displayProcessTable(procs, 35);
                pause();
                break;
            }
            case 4: {
                const std::string query = StringUtils::trim(promptLine("Enter name/PID filter: "));
                if (query.empty()) {
                    std::cout << formatter_.badgeWarn("INPUT") << " Filter cannot be empty.\n";
                    break;
                }
                const auto matches = controller_.searchProcesses(query);
                std::cout << "  Found " << matches.size() << " matching process(es).\n\n";
                displayProcessTable(matches, 50);
                pause();
                break;
            }
            case 5: {
                const auto pid = promptInt("Enter PID to inspect: ", 0, 2147483647);
                if (!pid.has_value()) {
                    break;
                }
                const auto info = controller_.inspectProcess(static_cast<std::uint32_t>(*pid));
                if (!info.has_value()) {
                    std::cout << formatter_.badgeWarn("NOT_FOUND")
                              << " No accessible process found with PID " << *pid << ".\n";
                } else {
                    formatter_.printDivider(72, '-');
                    std::cout << "  PID            : " << info->pid << '\n';
                    std::cout << "  Parent PID     : " << info->parentPid << '\n';
                    std::cout << "  Name           : " << info->name << '\n';
                    std::cout << "  Threads        : " << info->threadCount << '\n';
                    std::cout << "  Working Set    : "
                              << (info->memoryAccessible ? StringUtils::formatBytes(info->workingSetBytes)
                                                         : "N/A (access restricted)") << '\n';
                    std::cout << "  Image Path     : "
                              << (info->fullPath.empty() ? "N/A (access restricted)" : info->fullPath) << '\n';
                    std::cout << "  Kernel Time    : "
                              << (info->kernelTime100ns / 10000) << " ms\n";
                    std::cout << "  User Time      : "
                              << (info->userTime100ns / 10000) << " ms\n";
                    std::cout << "  Status         : "
                              << (info->accessDenied ? "ACCESS_DENIED (partial metadata)" : "OK") << '\n';
                    std::cout << "  Running        : " << (info->running ? "Yes" : "No") << '\n';
                    if (!info->running) {
                        std::cout << "  Exit Code      : " << info->exitCode << '\n';
                    }
                    formatter_.printDivider(72, '-');
                }
                pause();
                break;
            }
            case 0:
                inMenu = false;
                break;
        }
    }
}

void ConsoleUI::displayProcessTable(const std::vector<ProcessInfo>& processes, std::size_t maxRows) const {
    if (processes.empty()) {
        std::cout << "  No processes to display.\n";
        return;
    }

    std::vector<std::vector<std::string>> rows;
    const std::size_t limit = std::min(processes.size(), maxRows);
    rows.reserve(limit);
    std::size_t restrictedCount = 0;

    for (const auto& p : processes) {
        if (p.accessDenied) {
            ++restrictedCount;
        }
    }

    for (std::size_t i = 0; i < limit; ++i) {
        const auto& p = processes[i];
        rows.push_back({
            std::to_string(p.pid),
            std::to_string(p.parentPid),
            p.name,
            std::to_string(p.threadCount),
            p.memoryAccessible ? StringUtils::formatBytes(p.workingSetBytes) : "N/A",
            p.accessDenied ? "ACCESS_DENIED" : "OK"
        });
    }

    formatter_.printTable(
        {"PID", "PPID", "PROCESS NAME", "THREADS", "MEMORY", "ACCESS"},
        {8, 8, 28, 8, 12, 14},
        rows);
    std::cout << "\n  Showing " << limit << " of " << processes.size()
              << " total process(es) | Restricted/partial: " << restrictedCount << '\n';
}

void ConsoleUI::handleResourceMonitoring() {
    bool inMenu = true;
    while (inMenu && std::cin) {
        formatter_.printSectionHeader("Module 2: CPU & Memory Resource Monitoring (TG-02)");
        std::cout << "  [1] Take Single CPU & RAM Snapshot\n";
        std::cout << "  [2] Live Auto-Refresh Monitor (multiple samples)\n";
        std::cout << "  [0] Back to Main Menu\n";
        formatter_.printDivider(88, '-');

        const auto opt = promptInt("Select option [0-2]: ", 0, 2);
        if (!opt.has_value()) {
            continue;
        }

        switch (*opt) {
            case 1: {
                const auto snap = controller_.captureResourceSnapshot();
                displayResourceSnapshot(snap);
                pause();
                break;
            }
            case 2: {
                const auto samples = promptInt("Number of samples to collect [2-30]: ", 2, 30);
                if (!samples.has_value()) {
                    break;
                }
                const auto intervalSec = promptInt("Interval between samples in seconds [1-10]: ", 1, 10);
                if (!intervalSec.has_value()) {
                    break;
                }
                for (int i = 1; i <= *samples; ++i) {
                    std::cout << "\n  --- Sample " << i << " / " << *samples << " ---\n";
                    const auto snap = controller_.captureResourceSnapshot();
                    displayResourceSnapshot(snap);
                    if (i < *samples) {
                        std::this_thread::sleep_for(std::chrono::seconds(*intervalSec));
                    }
                }
                pause();
                break;
            }
            case 0:
                inMenu = false;
                break;
        }
    }
}

void ConsoleUI::displayResourceSnapshot(const SystemResourceSnapshot& snap) const {
    formatter_.printDivider(76, '-');
    std::cout << std::fixed << std::setprecision(1);
    std::cout << "  Timestamp      : " << snap.timestamp << '\n';
    std::cout << "  CPU Usage      : " << formatter_.buildBar(snap.cpuUsagePercent, 30)
              << "  " << std::setw(5) << snap.cpuUsagePercent << "%\n";
    std::cout << "  Physical RAM   : " << formatter_.buildBar(static_cast<double>(snap.ramLoadPercent), 30)
              << "  " << std::setw(5) << snap.ramLoadPercent << "%\n";
    std::cout << "  Total RAM      : " << StringUtils::formatBytes(snap.totalRamBytes) << '\n';
    std::cout << "  Used RAM       : " << StringUtils::formatBytes(snap.usedRamBytes) << '\n';
    std::cout << "  Available RAM  : " << StringUtils::formatBytes(snap.availableRamBytes) << '\n';
    std::cout << "  Logical Cores  : " << snap.logicalCores << '\n';
    std::cout << "  System Uptime  : " << StringUtils::formatDuration(snap.uptimeSeconds) << '\n';
    formatter_.printDivider(76, '-');
}

void ConsoleUI::handleTaskScheduling() {
    bool inMenu = true;
    while (inMenu && std::cin) {
        formatter_.printSectionHeader("Module 3: In-Application Task Scheduling (TG-03)");
        std::cout << "  [1] Create Scheduled Task\n";
        std::cout << "  [2] View Scheduled Tasks\n";
        std::cout << "  [3] Cancel Pending / Periodic Task\n";
        std::cout << "  [4] Clear Completed / Cancelled Tasks\n";
        std::cout << "  [0] Back to Main Menu\n";
        formatter_.printDivider(88, '-');

        const auto opt = promptInt("Select option [0-4]: ", 0, 4);
        if (!opt.has_value()) {
            continue;
        }

        switch (*opt) {
            case 1: {
                TaskCreateRequest req;
                req.name = StringUtils::trim(promptLine("Task name: "));
                if (req.name.empty()) {
                    std::cout << formatter_.badgeWarn("INPUT") << " Task name cannot be empty.\n";
                    break;
                }
                std::cout << "  Action Types:\n";
                std::cout << "    [1] Resource Snapshot (CPU & RAM)\n";
                std::cout << "    [2] Process Count Check\n";
                std::cout << "    [3] File Integrity Check (verify all baselines)\n";
                std::cout << "    [4] Fault Watchdog Sweep\n";
                std::cout << "    [5] Custom Notification Message\n";
                const auto act = promptInt("Select action type [1-5]: ", 1, 5);
                if (!act.has_value()) {
                    break;
                }
                switch (*act) {
                    case 1: req.actionType = TaskActionType::ResourceSnapshot; break;
                    case 2: req.actionType = TaskActionType::ProcessCountCheck; break;
                    case 3: req.actionType = TaskActionType::FileIntegrityCheck; break;
                    case 4: req.actionType = TaskActionType::FaultWatchdogSweep; break;
                    case 5:
                        req.actionType = TaskActionType::CustomMessage;
                        req.actionArgument = StringUtils::trim(promptLine("Notification text: "));
                        break;
                }

                const auto delay = promptInt("Initial delay in seconds [0-3600]: ", 0, 3600);
                if (!delay.has_value()) {
                    break;
                }
                const auto repeat = promptInt("Repeat interval in seconds (0 = one-shot) [0-3600]: ", 0, 3600);
                if (!repeat.has_value()) {
                    break;
                }
                req.delaySeconds = static_cast<std::uint32_t>(*delay);
                req.repeatIntervalSeconds = static_cast<std::uint32_t>(*repeat);

                const auto id = controller_.scheduleTask(req);
                std::cout << formatter_.badgeOk("SCHEDULED")
                          << " Task #" << id << " '" << req.name << "' queued.\n";
                pause();
                break;
            }
            case 2: {
                const auto tasks = controller_.getScheduledTasks();
                if (tasks.empty()) {
                    std::cout << "  No scheduled tasks registered.\n";
                } else {
                    std::vector<std::vector<std::string>> rows;
                    rows.reserve(tasks.size());
                    for (const auto& t : tasks) {
                        rows.push_back({
                            std::to_string(t.id),
                            t.name,
                            StringUtils::taskActionToString(t.actionType),
                            StringUtils::taskStatusToString(t.status),
                            t.repeatIntervalSeconds == 0
                                ? "One-shot"
                                : ("Every " + std::to_string(t.repeatIntervalSeconds) + "s"),
                            std::to_string(t.runCount),
                            t.nextRunEpoch > 0 ? StringUtils::formatTimestamp(t.nextRunEpoch) : "-",
                            t.lastResult
                        });
                    }
                    formatter_.printTable(
                        {"ID", "NAME", "ACTION", "STATUS", "SCHEDULE", "RUNS", "NEXT RUN", "LAST RESULT"},
                        {4, 16, 20, 10, 10, 5, 19, 26},
                        rows);
                }
                pause();
                break;
            }
            case 3: {
                const auto id = promptInt("Enter Task ID to cancel: ", 1, 1000000);
                if (!id.has_value()) {
                    break;
                }
                if (controller_.cancelScheduledTask(static_cast<std::uint64_t>(*id))) {
                    std::cout << formatter_.badgeOk("CANCELLED")
                              << " Task #" << *id << " cancelled.\n";
                } else {
                    std::cout << formatter_.badgeWarn("NOT_CANCELLED")
                              << " Task #" << *id << " not found or not in PENDING state.\n";
                }
                pause();
                break;
            }
            case 4: {
                const auto removed = controller_.clearFinishedTasks();
                std::cout << formatter_.badgeInfo("CLEARED")
                          << " Removed " << removed << " finished task(s).\n";
                pause();
                break;
            }
            case 0:
                inMenu = false;
                break;
        }
    }
}

void ConsoleUI::handleFileIntegrity() {
    bool inMenu = true;
    while (inMenu && std::cin) {
        formatter_.printSectionHeader("Module 4: SHA-256 File Integrity Monitoring (TG-04)");
        std::cout << "  [1] Register / Update Baseline Hash for a File\n";
        std::cout << "  [2] View Registered Baselines\n";
        std::cout << "  [3] Verify Single Tracked File\n";
        std::cout << "  [4] Verify All Tracked Files\n";
        std::cout << "  [5] Remove Tracked Baseline\n";
        std::cout << "  [0] Back to Main Menu\n";
        formatter_.printDivider(88, '-');

        const auto opt = promptInt("Select option [0-5]: ", 0, 5);
        if (!opt.has_value()) {
            continue;
        }

        switch (*opt) {
            case 1: {
                const std::string path = promptLine("Enter file path to baseline: ");
                std::string error;
                const auto rec = controller_.registerIntegrityBaseline(path, error);
                if (!rec.has_value()) {
                    std::cout << formatter_.badgeError("ERROR") << " " << error << '\n';
                } else {
                    std::cout << formatter_.badgeOk("SAVED") << " Baseline recorded!\n";
                    std::cout << "  File    : " << rec->filePath << '\n';
                    std::cout << "  Size    : " << StringUtils::formatBytes(rec->fileSizeBytes) << '\n';
                    std::cout << "  SHA-256 : " << rec->baselineSha256 << '\n';
                }
                pause();
                break;
            }
            case 2: {
                const auto baselines = controller_.getIntegrityBaselines();
                if (baselines.empty()) {
                    std::cout << "  No file integrity baselines stored yet.\n";
                } else {
                    std::vector<std::vector<std::string>> rows;
                    rows.reserve(baselines.size());
                    for (const auto& b : baselines) {
                        rows.push_back({
                            b.filePath,
                            StringUtils::formatBytes(b.fileSizeBytes),
                            b.baselineSha256.substr(0, 16) + "...",
                            b.registeredAt
                        });
                    }
                    formatter_.printTable(
                        {"FILE PATH", "SIZE", "SHA-256 (PREFIX)", "REGISTERED AT"},
                        {40, 12, 20, 19},
                        rows);
                }
                pause();
                break;
            }
            case 3: {
                const std::string path = promptLine("Enter tracked file path to verify: ");
                const auto res = controller_.verifyIntegrityFile(path);
                if (res.status == IntegrityStatus::Intact) {
                    std::cout << formatter_.badgeOk("INTACT") << " " << res.message << '\n';
                } else if (res.status == IntegrityStatus::Modified) {
                    std::cout << formatter_.badgeError("MODIFIED") << " " << res.message << '\n';
                    std::cout << "  Baseline SHA-256: " << res.baselineSha256 << '\n';
                    std::cout << "  Current  SHA-256: " << res.currentSha256 << '\n';
                } else {
                    std::cout << formatter_.badgeWarn(StringUtils::integrityStatusToString(res.status))
                              << " " << res.message << '\n';
                }
                pause();
                break;
            }
            case 4: {
                const auto results = controller_.verifyAllIntegrityBaselines();
                if (results.empty()) {
                    std::cout << "  No baselines registered to verify.\n";
                } else {
                    std::vector<std::vector<std::string>> rows;
                    rows.reserve(results.size());
                    for (const auto& r : results) {
                        rows.push_back({
                            r.filePath,
                            StringUtils::integrityStatusToString(r.status),
                            r.baselineSha256.substr(0, 12) + "...",
                            r.currentSha256.empty() ? "-" : (r.currentSha256.substr(0, 12) + "..."),
                            r.message
                        });
                    }
                    formatter_.printTable(
                        {"FILE PATH", "STATUS", "BASELINE", "CURRENT", "DETAIL"},
                        {30, 11, 15, 15, 28},
                        rows);
                }
                pause();
                break;
            }
            case 5: {
                const std::string path = promptLine("Enter tracked file path to remove: ");
                if (promptConfirmation("Remove baseline for '" + path + "'? [y/N]: ")) {
                    if (controller_.removeIntegrityBaseline(path)) {
                        std::cout << formatter_.badgeOk("REMOVED") << " Baseline deleted.\n";
                    } else {
                        std::cout << formatter_.badgeWarn("NOT_FOUND") << " Path not in baseline store.\n";
                    }
                } else {
                    std::cout << formatter_.badgeInfo("CANCELLED") << " Baseline kept.\n";
                }
                pause();
                break;
            }
            case 0:
                inMenu = false;
                break;
        }
    }
}

void ConsoleUI::handleFaultDetectionAndRecovery() {
    bool inMenu = true;
    while (inMenu && std::cin) {
        formatter_.printSectionHeader("Module 5: Fault Detection & Controlled Recovery (TG-05 / TG-06)");
        std::cout << "  [1] Launch Controlled Test Process (taskguard_dummy.exe)\n";
        std::cout << "  [2] Add Existing Running PID to Watchlist\n";
        std::cout << "  [3] View Watchlist\n";
        std::cout << "  [4] Scan for Faults & Run Confirmation-Gated Recovery\n";
        std::cout << "  [5] Remove Process from Watchlist\n";
        std::cout << "  [0] Back to Main Menu\n";
        formatter_.printDivider(88, '-');

        const auto opt = promptInt("Select option [0-5]: ", 0, 5);
        if (!opt.has_value()) {
            continue;
        }

        switch (*opt) {
            case 1: {
                std::cout << "  Controlled Dummy Modes:\n";
                std::cout << "    [1] normal   (healthy heartbeat worker)\n";
                std::cout << "    [2] crash    (exits with code 42 after delay)\n";
                std::cout << "    [3] hang     (stops updating heartbeat after delay)\n";
                std::cout << "    [4] highmem  (allocates bounded RAM block to breach limit)\n";
                const auto modeChoice = promptInt("Select mode [1-4]: ", 1, 4);
                if (!modeChoice.has_value()) {
                    break;
                }
                std::string mode = "normal";
                std::uint32_t afterSec = 2;
                std::uint32_t allocMB = 64;
                std::uint64_t memThreshMB = 50;
                std::uint32_t hbTimeoutSec = 4;

                if (*modeChoice == 2) {
                    mode = "crash";
                    const auto a = promptInt("Seconds before simulated crash [0-60]: ", 0, 60);
                    if (!a.has_value()) break;
                    afterSec = static_cast<std::uint32_t>(*a);
                } else if (*modeChoice == 3) {
                    mode = "hang";
                    const auto a = promptInt("Seconds before simulated hang [0-60]: ", 0, 60);
                    if (!a.has_value()) break;
                    afterSec = static_cast<std::uint32_t>(*a);
                    hbTimeoutSec = 3;
                } else if (*modeChoice == 4) {
                    mode = "highmem";
                    const auto mb = promptInt("RAM block to allocate in MB [16-256]: ", 16, 256);
                    if (!mb.has_value()) break;
                    allocMB = static_cast<std::uint32_t>(*mb);
                    memThreshMB = static_cast<std::uint64_t>(std::max(8, *mb - 16));
                }

                std::string err;
                const auto pid = controller_.launchDummyWorker(
                    mode, afterSec, allocMB, memThreshMB, hbTimeoutSec, err);
                if (!pid.has_value()) {
                    std::cout << formatter_.badgeError("ERROR") << " " << err << '\n';
                } else {
                    std::cout << formatter_.badgeOk("LAUNCHED")
                              << " taskguard_dummy.exe started with PID " << *pid
                              << " [mode=" << mode << "]. Added to watchlist.\n";
                }
                pause();
                break;
            }
            case 2: {
                const auto pid = promptInt("Enter existing PID to watch: ", 0, 2147483647);
                if (!pid.has_value()) break;
                const auto thresh = promptInt("Memory threshold in MB (0 = disable) [0-32768]: ", 0, 32768);
                if (!thresh.has_value()) break;
                std::string err;
                if (controller_.watchExistingProcess(
                        static_cast<std::uint32_t>(*pid),
                        static_cast<std::uint64_t>(*thresh),
                        err)) {
                    std::cout << formatter_.badgeOk("WATCHING") << " Added PID " << *pid << " to watchlist.\n";
                } else {
                    std::cout << formatter_.badgeError("ERROR") << " " << err << '\n';
                }
                pause();
                break;
            }
            case 3: {
                const auto list = controller_.getWatchlist();
                if (list.empty()) {
                    std::cout << "  Watchlist is empty.\n";
                } else {
                    std::vector<std::vector<std::string>> rows;
                    rows.reserve(list.size());
                    for (const auto& e : list) {
                        rows.push_back({
                            std::to_string(e.pid),
                            e.name,
                            e.isManagedDummy ? "Managed Dummy" : "User PID",
                            e.memoryThresholdMB > 0 ? (std::to_string(e.memoryThresholdMB) + " MB") : "Off",
                            e.heartbeatTimeoutSec > 0 ? (std::to_string(e.heartbeatTimeoutSec) + "s") : "Off"
                        });
                    }
                    formatter_.printTable(
                        {"PID", "NAME", "TYPE", "MEM LIMIT", "HB TIMEOUT"},
                        {8, 24, 15, 11, 11},
                        rows);
                }
                pause();
                break;
            }
            case 4: {
                const auto plans = controller_.scanFaultsAndPlanRecovery();
                if (plans.empty()) {
                    std::cout << formatter_.badgeOk("HEALTHY")
                              << " No faults detected across watched process(es).\n";
                    pause();
                    break;
                }

                for (const auto& plan : plans) {
                    formatter_.printDivider(80, '-');
                    std::cout << "  " << formatter_.badgeError("FAULT DETECTED")
                              << " PID " << plan.fault.pid << " (" << plan.fault.processName << ")\n";
                    std::cout << "  Fault Type     : " << StringUtils::faultTypeToString(plan.fault.faultType)
                              << "  [Severity: " << StringUtils::faultSeverityToString(plan.fault.severity) << "]\n";
                    std::cout << "  Summary        : " << plan.fault.summary << '\n';
                    std::cout << "  Recommendation : " << StringUtils::recoveryActionToString(plan.proposedAction) << '\n';
                    std::cout << "  Safety Guard   : " << (plan.targetAllowed ? "ALLOWED" : "BLOCKED")
                              << " - " << plan.guardReason << '\n';
                    std::cout << "  Risk Notice    : " << plan.riskExplanation << '\n';

                    if (!plan.targetAllowed) {
                        std::cout << formatter_.badgeWarn("BLOCKED")
                                  << " Recovery action refused automatically by SafeTargetGuard.\n";
                        continue;
                    }
                    if (plan.proposedAction == RecoveryAction::None) {
                        continue;
                    }

                    const bool confirmed = promptConfirmation(
                        "  Execute '" + StringUtils::recoveryActionToString(plan.proposedAction) +
                        "' on PID " + std::to_string(plan.fault.pid) + "? [y/N]: ");
                    const auto res = controller_.executeRecoveryPlan(plan, confirmed);
                    if (res.executed) {
                        std::cout << "  " << formatter_.badgeOk("RECOVERED") << " " << res.message << '\n';
                    } else if (res.cancelledByUser) {
                        std::cout << "  " << formatter_.badgeInfo("DECLINED") << " " << res.message << '\n';
                    } else if (res.blockedByGuard) {
                        std::cout << "  " << formatter_.badgeWarn("BLOCKED") << " " << res.message << '\n';
                    } else {
                        std::cout << "  " << formatter_.badgeError("FAILED") << " " << res.message << '\n';
                    }
                }
                pause();
                break;
            }
            case 5: {
                const auto pid = promptInt("Enter PID to remove from watchlist: ", 0, 2147483647);
                if (!pid.has_value()) break;
                if (controller_.removeWatchedProcess(static_cast<std::uint32_t>(*pid))) {
                    std::cout << formatter_.badgeOk("REMOVED") << " Stopped watching PID " << *pid << ".\n";
                } else {
                    std::cout << formatter_.badgeWarn("NOT_FOUND") << " PID not in watchlist.\n";
                }
                pause();
                break;
            }
            case 0:
                inMenu = false;
                break;
        }
    }
}

void ConsoleUI::handleDeadlockManagement() {
    const auto presets = controller_.getDeadlockPresets();
    BankerState activeState = presets.front().state;
    std::string activeLabel = presets.front().name;

    bool inMenu = true;
    while (inMenu && std::cin) {
        formatter_.printSectionHeader("Module 6: Deadlock & Resource Management - Banker's Algorithm (TG-07)");
        std::cout << "  Active Model: " << activeLabel << " ("
                  << activeState.processCount << " processes, "
                  << activeState.resourceCount << " resource types)\n\n";
        std::cout << "  [1] Load & Analyze Classic SAFE Preset\n";
        std::cout << "  [2] Load & Analyze UNSAFE / Deadlock-Prone Preset\n";
        std::cout << "  [3] Analyze Current Active State (Safety Check & Matrices)\n";
        std::cout << "  [4] Simulate Resource Request on Current Active State\n";
        std::cout << "  [5] Enter Custom Resource Allocation Matrices\n";
        std::cout << "  [0] Back to Main Menu\n";
        formatter_.printDivider(88, '-');

        const auto opt = promptInt("Select option [0-5]: ", 0, 5);
        if (!opt.has_value()) {
            continue;
        }

        switch (*opt) {
            case 1: {
                activeState = presets[0].state;
                activeLabel = presets[0].name;
                const auto res = controller_.analyzeBankerState(activeState);
                displayBankerState(activeState, res);
                displayBankerResult(res);
                pause();
                break;
            }
            case 2: {
                activeState = presets[1].state;
                activeLabel = presets[1].name;
                const auto res = controller_.analyzeBankerState(activeState);
                displayBankerState(activeState, res);
                displayBankerResult(res);
                pause();
                break;
            }
            case 3: {
                const auto res = controller_.analyzeBankerState(activeState);
                displayBankerState(activeState, res);
                displayBankerResult(res);
                pause();
                break;
            }
            case 4: {
                const auto procIdx = promptInt(
                    "Enter requesting process index [0-" +
                        std::to_string(activeState.processCount - 1) + "]: ",
                    0,
                    static_cast<int>(activeState.processCount - 1));
                if (!procIdx.has_value()) break;

                std::vector<int> req;
                req.reserve(activeState.resourceCount);
                bool okInput = true;
                for (std::size_t j = 0; j < activeState.resourceCount; ++j) {
                    const std::string rName = (j < activeState.resourceNames.size())
                                                  ? activeState.resourceNames[j]
                                                  : ("R" + std::to_string(j));
                    const auto val = promptInt("  Request units for " + rName + " [0-1000]: ", 0, 1000);
                    if (!val.has_value()) {
                        okInput = false;
                        break;
                    }
                    req.push_back(*val);
                }
                if (!okInput) break;

                const auto sim = controller_.simulateBankerRequest(
                    activeState, static_cast<std::size_t>(*procIdx), req);
                std::cout << '\n';
                if (sim.granted) {
                    std::cout << formatter_.badgeOk("GRANTED") << " " << sim.reason << '\n';
                    displayBankerResult(sim.safetyCheck);
                    if (promptConfirmation("Apply this allocation to the active state? [y/N]: ")) {
                        activeState = sim.resultingState;
                        std::cout << formatter_.badgeInfo("UPDATED") << " Active state updated.\n";
                    }
                } else {
                    std::cout << formatter_.badgeError("DENIED") << " " << sim.reason << '\n';
                    if (!sim.safetyCheck.explanation.empty()) {
                        displayBankerResult(sim.safetyCheck);
                    }
                }
                pause();
                break;
            }
            case 5: {
                const auto nOpt = promptInt("Number of processes [1-10]: ", 1, 10);
                if (!nOpt.has_value()) break;
                const auto mOpt = promptInt("Number of resource types [1-8]: ", 1, 8);
                if (!mOpt.has_value()) break;

                BankerState custom;
                custom.processCount = static_cast<std::size_t>(*nOpt);
                custom.resourceCount = static_cast<std::size_t>(*mOpt);
                custom.allocation.assign(custom.processCount, std::vector<int>(custom.resourceCount, 0));
                custom.max.assign(custom.processCount, std::vector<int>(custom.resourceCount, 0));
                custom.available.assign(custom.resourceCount, 0);

                for (std::size_t i = 0; i < custom.processCount; ++i) {
                    custom.processNames.push_back("P" + std::to_string(i));
                }
                for (std::size_t j = 0; j < custom.resourceCount; ++j) {
                    custom.resourceNames.push_back("R" + std::to_string(j));
                }

                auto readRow = [&](const std::string& label, std::vector<int>& outRow) -> bool {
                    const std::string line = promptLine(
                        label + " (" + std::to_string(custom.resourceCount) + " space-separated ints): ");
                    std::istringstream iss(line);
                    for (std::size_t j = 0; j < custom.resourceCount; ++j) {
                        if (!(iss >> outRow[j])) {
                            std::cout << formatter_.badgeError("INVALID")
                                      << " Expected " << custom.resourceCount << " integers.\n";
                            return false;
                        }
                    }
                    return true;
                };

                if (!readRow("Available", custom.available)) break;
                bool okRows = true;
                for (std::size_t i = 0; i < custom.processCount; ++i) {
                    if (!readRow("Allocation[" + custom.processNames[i] + "]", custom.allocation[i])) {
                        okRows = false;
                        break;
                    }
                }
                if (!okRows) break;
                for (std::size_t i = 0; i < custom.processCount; ++i) {
                    if (!readRow("Max[" + custom.processNames[i] + "]", custom.max[i])) {
                        okRows = false;
                        break;
                    }
                }
                if (!okRows) break;

                const auto res = controller_.analyzeBankerState(custom);
                if (!res.validInput) {
                    std::cout << formatter_.badgeError("INVALID_STATE") << " " << res.explanation << '\n';
                } else {
                    activeState = std::move(custom);
                    activeLabel = "Custom User State";
                    displayBankerState(activeState, res);
                    displayBankerResult(res);
                }
                pause();
                break;
            }
            case 0:
                inMenu = false;
                break;
        }
    }
}

void ConsoleUI::displayBankerState(const BankerState& state, const BankerResult& result) const {
    auto fmtVec = [](const std::vector<int>& v) {
        std::ostringstream oss;
        oss << "[";
        for (std::size_t i = 0; i < v.size(); ++i) {
            if (i > 0) oss << " ";
            oss << std::setw(2) << v[i];
        }
        oss << "]";
        return oss.str();
    };

    std::cout << "\n  Resources: ";
    for (std::size_t j = 0; j < state.resourceCount; ++j) {
        if (j > 0) std::cout << ", ";
        std::cout << ((j < state.resourceNames.size()) ? state.resourceNames[j] : ("R" + std::to_string(j)));
    }
    std::cout << "   |   Available: " << fmtVec(state.available) << "\n\n";

    std::vector<std::vector<std::string>> rows;
    for (std::size_t i = 0; i < state.processCount; ++i) {
        const std::string pName = (i < state.processNames.size()) ? state.processNames[i] : ("P" + std::to_string(i));
        rows.push_back({
            pName,
            fmtVec(state.allocation[i]),
            fmtVec(state.max[i]),
            (i < result.need.size()) ? fmtVec(result.need[i]) : "-"
        });
    }
    formatter_.printTable({"PROCESS", "ALLOCATION", "MAX", "NEED (MAX - ALLOC)"}, {9, 18, 18, 20}, rows);
}

void ConsoleUI::displayBankerResult(const BankerResult& result) const {
    std::cout << '\n';
    if (!result.validInput) {
        std::cout << "  " << formatter_.badgeError("INVALID") << " " << result.explanation << '\n';
        return;
    }

    if (result.isSafe) {
        std::cout << "  " << formatter_.badgeOk("SAFE") << " " << result.explanation << '\n';
        if (!result.trace.empty()) {
            std::cout << "\n  Execution Trace:\n";
            for (const auto& step : result.trace) {
                std::cout << "    - " << step.processName << " satisfies Need; Work updates ";
                auto printV = [](const std::vector<int>& v) {
                    std::cout << "[";
                    for (std::size_t i = 0; i < v.size(); ++i) {
                        if (i > 0) std::cout << ",";
                        std::cout << v[i];
                    }
                    std::cout << "]";
                };
                printV(step.workBefore);
                std::cout << " -> ";
                printV(step.workAfter);
                std::cout << '\n';
            }
        }
    } else {
        std::cout << "  " << formatter_.badgeError("UNSAFE") << " " << result.explanation << '\n';
        if (!result.conflicts.empty()) {
            std::cout << "\n  Detected Resource Conflicts:\n";
            for (const auto& conflict : result.conflicts) {
                std::cout << "    * " << conflict.processName << " is BLOCKED:\n";
                for (const auto& line : conflict.holdersSummary) {
                    std::cout << "        - " << line << '\n';
                }
            }
            std::cout << "\n  Suggested Resolution: Increase available pool, reduce max claims, "
                         "or terminate/rollback one holding process with user approval.\n";
        }
    }
}

void ConsoleUI::showAuditLogs() const {
    formatter_.printSectionHeader("Recent Audit Log (" + controller_.getAuditLogPath() + ")");
    const auto entries = controller_.getRecentAuditLogs(30);
    if (entries.empty()) {
        std::cout << "  No audit entries recorded yet.\n";
    } else {
        for (const auto& entry : entries) {
            std::cout << "  " << entry << '\n';
        }
    }
    pause();
}

std::string ConsoleUI::promptLine(const std::string& prompt) const {
    std::cout << prompt << std::flush;
    std::string line;
    if (!std::getline(std::cin, line)) {
        return {};
    }
    if (!line.empty() && line.back() == '\r') {
        line.pop_back();
    }
    if (line.size() >= 3 &&
        static_cast<unsigned char>(line[0]) == 0xEF &&
        static_cast<unsigned char>(line[1]) == 0xBB &&
        static_cast<unsigned char>(line[2]) == 0xBF) {
        line.erase(0, 3);
    }
    return line;
}

std::optional<int> ConsoleUI::promptInt(const std::string& prompt, int minVal, int maxVal) const {
    const std::string raw = StringUtils::trim(promptLine(prompt));
    if (raw.empty()) {
        return std::nullopt;
    }
    try {
        std::size_t pos = 0;
        const int value = std::stoi(raw, &pos);
        if (pos != raw.size() || value < minVal || value > maxVal) {
            std::cout << formatter_.badgeError("INVALID")
                      << " Enter an integer between " << minVal << " and " << maxVal << ".\n";
            return std::nullopt;
        }
        return value;
    } catch (const std::exception&) {
        std::cout << formatter_.badgeError("INVALID") << " Not a valid integer.\n";
        return std::nullopt;
    }
}

bool ConsoleUI::promptConfirmation(const std::string& prompt) const {
    const std::string raw = StringUtils::toLower(StringUtils::trim(promptLine(prompt)));
    return (raw == "y" || raw == "yes");
}

void ConsoleUI::pause() const {
    if (!std::cin) {
        return;
    }
    std::cout << '\n';
    (void)promptLine("Press Enter to continue...");
}

} // namespace taskguard

