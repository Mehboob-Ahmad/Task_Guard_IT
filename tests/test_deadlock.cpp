#include "modules/DeadlockAnalyzer.h"

#include <iostream>
#include <string>

void tgAssert(bool condition, const std::string& message, const char* file, int line);
#define TG_ASSERT(cond, msg) tgAssert((cond), (msg), __FILE__, __LINE__)

void runDeadlockTests() {
    std::cout << "  [Test] DeadlockAnalyzer / Banker's Algorithm (TG-07)...\n";
    taskguard::DeadlockAnalyzer analyzer;
    const auto presets = analyzer.getPresets();
    TG_ASSERT(presets.size() >= 2, "At least two built-in presets should exist");

    // 1. Classic Silberschatz safe preset -> SAFE with all 5 processes.
    const auto safeRes = analyzer.runSafetyCheck(presets[0].state);
    TG_ASSERT(safeRes.validInput && safeRes.isSafe, "Classic Silberschatz preset must be SAFE");
    TG_ASSERT(safeRes.safeSequence.size() == 5, "Safe sequence must include all 5 processes");
    TG_ASSERT(safeRes.conflicts.empty(), "Safe state must report zero conflicts");

    // 2. Safe resource request: P1 requests (1, 0, 2) -> GRANTED.
    const auto grantSim = analyzer.simulateResourceRequest(presets[0].state, 1, {1, 0, 2});
    TG_ASSERT(grantSim.validRequest && grantSim.granted, "P1 request (1,0,2) must be GRANTED");
    TG_ASSERT(grantSim.resultingState.available[0] == 2 &&
              grantSim.resultingState.available[2] == 0,
              "Available vector must update after granted request");

    // 3. Unsafe resource request: P0 requests (0, 3, 0) leaves (3,0,2), where NO process can finish -> DENIED & rolled back.
    const auto denySim = analyzer.simulateResourceRequest(presets[0].state, 0, {0, 3, 0});
    TG_ASSERT(denySim.validRequest && !denySim.granted, "Unsafe request must be DENIED");
    TG_ASSERT(denySim.resultingState.available == presets[0].state.available,
              "Denied unsafe request must rollback available vector");

    // 4. Request exceeding Need -> invalid.
    const auto invalidReq = analyzer.simulateResourceRequest(presets[0].state, 1, {5, 0, 0});
    TG_ASSERT(!invalidReq.validRequest && !invalidReq.granted,
              "Request exceeding Need must be rejected as invalid");

    // 5. Classic unsafe/deadlock preset -> UNSAFE with conflict diagnostics & holder attribution.
    const auto unsafeRes = analyzer.runSafetyCheck(presets[1].state);
    TG_ASSERT(unsafeRes.validInput && !unsafeRes.isSafe, "Deadlock preset must be UNSAFE");
    TG_ASSERT(!unsafeRes.conflicts.empty(), "Unsafe state must report blocked process conflicts");
    TG_ASSERT(!unsafeRes.conflicts.front().holdersSummary.empty(),
              "Conflict explanation must identify resource holders");

    // 6. Invalid matrix (Allocation > Max) rejected.
    taskguard::BankerState bad = presets[0].state;
    bad.allocation[0][0] = 99;
    const auto badRes = analyzer.runSafetyCheck(bad);
    TG_ASSERT(!badRes.validInput && !badRes.isSafe, "Allocation > Max must be rejected");
}

