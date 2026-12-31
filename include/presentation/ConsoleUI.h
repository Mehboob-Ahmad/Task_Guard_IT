#ifndef TASKGUARD_PRESENTATION_CONSOLE_UI_H
#define TASKGUARD_PRESENTATION_CONSOLE_UI_H

#include "controller/TaskGuardController.h"
#include "presentation/TableFormatter.h"

#include <cstdint>
#include <optional>
#include <string>

namespace taskguard {

/**
 * Interactive console presentation layer. Handles menus, validated input
 * parsing, formatted output, and mandatory user confirmation prompts.
 */
class ConsoleUI {
public:
    ConsoleUI(TaskGuardController& controller, TableFormatter& formatter);

    void run();

private:
    void showMainMenu() const;
    void handleProcessMonitoring();
    void displayProcessTable(const std::vector<ProcessInfo>& processes, std::size_t maxRows) const;
    void handleResourceMonitoring();
    void displayResourceSnapshot(const SystemResourceSnapshot& snap) const;
    void handleTaskScheduling();
    void handleFileIntegrity();
    void handleFaultDetectionAndRecovery();
    void handleDeadlockManagement();
    void displayBankerState(const BankerState& state, const BankerResult& result) const;
    void displayBankerResult(const BankerResult& result) const;
    void showAuditLogs() const;

    // Input helpers (strictly std::getline + validated parsing)
    std::string promptLine(const std::string& prompt) const;
    std::optional<int> promptInt(const std::string& prompt, int minVal, int maxVal) const;
    bool promptConfirmation(const std::string& prompt) const;
    void pause() const;

    TaskGuardController& controller_;
    TableFormatter& formatter_;
};

} // namespace taskguard

#endif // TASKGUARD_PRESENTATION_CONSOLE_UI_H

