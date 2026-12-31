#include "common/AuditLogger.h"
#include "common/SafeTargetGuard.h"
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
#include "presentation/ConsoleUI.h"
#include "presentation/TableFormatter.h"

#include <exception>
#include <filesystem>
#include <iostream>

int main() {
    try {
        std::error_code ec;
        std::filesystem::create_directories("data", ec);

        taskguard::AuditLogger auditLogger("data/taskguard.log");
        taskguard::Win32ProcessAdapter processAdapter;
        taskguard::Win32ResourceAdapter resourceAdapter;
        taskguard::Win32CryptoAdapter cryptoAdapter;
        taskguard::SafeTargetGuard safeGuard(processAdapter.getCurrentPid());

        taskguard::ProcessMonitor processMonitor(processAdapter);
        taskguard::ResourceMonitor resourceMonitor(resourceAdapter);
        taskguard::TaskScheduler taskScheduler;
        taskguard::FileIntegrityMonitor fileIntegrityMonitor(
            cryptoAdapter, auditLogger, "data/integrity_baselines.db");
        taskguard::FaultDetector faultDetector(processAdapter, auditLogger);
        taskguard::RecoveryManager recoveryManager(processAdapter, safeGuard, auditLogger);
        taskguard::DeadlockAnalyzer deadlockAnalyzer;

        taskScheduler.start();

        taskguard::TaskGuardController controller(
            auditLogger,
            processMonitor,
            resourceMonitor,
            taskScheduler,
            fileIntegrityMonitor,
            faultDetector,
            recoveryManager,
            deadlockAnalyzer);
        taskguard::TableFormatter formatter;
        taskguard::ConsoleUI ui(controller, formatter);

        ui.run();
        taskScheduler.stop();
        return 0;
    } catch (const std::exception& ex) {
        std::cerr << "[FATAL] Unhandled exception in TASKGUARD IT: " << ex.what() << '\n';
        return 1;
    } catch (...) {
        std::cerr << "[FATAL] Unknown fatal error in TASKGUARD IT.\n";
        return 2;
    }
}
