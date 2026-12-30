#ifndef TASKGUARD_MODULES_DEADLOCK_ANALYZER_H
#define TASKGUARD_MODULES_DEADLOCK_ANALYZER_H

#include "common/Models.h"

#include <cstddef>
#include <string>
#include <vector>

namespace taskguard {

/**
 * Pure C++17 resource-allocation simulator implementing Banker's Algorithm:
 *   - State validation (dimensions, non-negativity, Allocation <= Max)
 *   - Safety Algorithm with step-by-step Work vector trace
 *   - Resource-Request Simulation with automatic rollback on unsafe state
 *   - Plain-English conflict explanation naming blocked processes, exact unmet
 *     resource deficits, and holding processes
 */
class DeadlockAnalyzer {
public:
    bool validateState(const BankerState& state, std::string& errorOut) const;
    BankerResult runSafetyCheck(const BankerState& state) const;
    RequestSimulationResult simulateResourceRequest(const BankerState& state,
                                                    std::size_t processIndex,
                                                    const std::vector<int>& request) const;

    std::vector<BankerPreset> getPresets() const;
    static std::vector<std::vector<int>> computeNeedMatrix(const BankerState& state);
};

} // namespace taskguard

#endif // TASKGUARD_MODULES_DEADLOCK_ANALYZER_H

