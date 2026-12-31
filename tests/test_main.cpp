#include <exception>
#include <iostream>
#include <string>

void runSchedulerTests();
void runIntegrityTests();
void runRecoveryGuardTests();
void runDeadlockTests();
void runIntegrationAndEdgeTests();

namespace {
int g_failures = 0;
int g_assertions = 0;
} // namespace

void tgAssert(bool condition, const std::string& message, const char* file, int line) {
    ++g_assertions;
    if (!condition) {
        ++g_failures;
        std::cerr << "[FAIL] " << file << ":" << line << " -> " << message << '\n';
    }
}

int main() {
    try {
        std::cout << "=== Running TASKGUARD IT Unit Tests ===\n";
        runSchedulerTests();
        runIntegrityTests();
        runRecoveryGuardTests();
        runDeadlockTests();
        runIntegrationAndEdgeTests();
    } catch (const std::exception& ex) {
        std::cerr << "[EXCEPTION] " << ex.what() << '\n';
        return 1;
    }

    std::cout << "Assertions run: " << g_assertions << " | Failures: " << g_failures << '\n';
    return (g_failures == 0) ? 0 : 1;
}

