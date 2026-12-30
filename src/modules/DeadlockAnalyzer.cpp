#include "modules/DeadlockAnalyzer.h"

#include <sstream>

namespace taskguard {

namespace {

std::string formatVector(const std::vector<int>& vec) {
    std::ostringstream oss;
    oss << "[";
    for (std::size_t i = 0; i < vec.size(); ++i) {
        if (i > 0) {
            oss << ", ";
        }
        oss << vec[i];
    }
    oss << "]";
    return oss.str();
}

std::string getProcName(const BankerState& state, std::size_t i) {
    if (i < state.processNames.size() && !state.processNames[i].empty()) {
        return state.processNames[i];
    }
    return "P" + std::to_string(i);
}

std::string getResName(const BankerState& state, std::size_t j) {
    if (j < state.resourceNames.size() && !state.resourceNames[j].empty()) {
        return state.resourceNames[j];
    }
    return "R" + std::to_string(j);
}

} // namespace

std::vector<std::vector<int>> DeadlockAnalyzer::computeNeedMatrix(const BankerState& state) {
    std::vector<std::vector<int>> need(
        state.processCount, std::vector<int>(state.resourceCount, 0));
    for (std::size_t i = 0; i < state.processCount; ++i) {
        for (std::size_t j = 0; j < state.resourceCount; ++j) {
            need[i][j] = state.max[i][j] - state.allocation[i][j];
        }
    }
    return need;
}

bool DeadlockAnalyzer::validateState(const BankerState& state, std::string& errorOut) const {
    if (state.processCount == 0 || state.resourceCount == 0) {
        errorOut = "Process count and resource count must both be greater than zero.";
        return false;
    }
    if (state.available.size() != state.resourceCount) {
        errorOut = "Available vector length does not match resource count.";
        return false;
    }
    if (state.max.size() != state.processCount || state.allocation.size() != state.processCount) {
        errorOut = "Max/Allocation row count does not match process count.";
        return false;
    }
    for (std::size_t j = 0; j < state.resourceCount; ++j) {
        if (state.available[j] < 0) {
            errorOut = "Available resource count for " + getResName(state, j) + " cannot be negative.";
            return false;
        }
    }
    for (std::size_t i = 0; i < state.processCount; ++i) {
        if (state.max[i].size() != state.resourceCount || state.allocation[i].size() != state.resourceCount) {
            errorOut = "Row " + getProcName(state, i) + " column count does not match resource count.";
            return false;
        }
        for (std::size_t j = 0; j < state.resourceCount; ++j) {
            if (state.max[i][j] < 0 || state.allocation[i][j] < 0) {
                errorOut = "Matrix values cannot be negative at (" +
                           getProcName(state, i) + ", " + getResName(state, j) + ").";
                return false;
            }
            if (state.allocation[i][j] > state.max[i][j]) {
                errorOut = "Invalid state: Allocation exceeds Max for " +
                           getProcName(state, i) + " on resource " + getResName(state, j) + ".";
                return false;
            }
        }
    }
    return true;
}

BankerResult DeadlockAnalyzer::runSafetyCheck(const BankerState& state) const {
    BankerResult result;
    std::string validationError;
    if (!validateState(state, validationError)) {
        result.validInput = false;
        result.isSafe = false;
        result.explanation = validationError;
        return result;
    }

    const std::size_t n = state.processCount;
    const std::size_t m = state.resourceCount;

    result.need = computeNeedMatrix(state);
    std::vector<int> work = state.available;
    std::vector<bool> finish(n, false);

    bool progressed = true;
    while (progressed) {
        progressed = false;
        for (std::size_t i = 0; i < n; ++i) {
            if (finish[i]) {
                continue;
            }
            bool canFinish = true;
            for (std::size_t j = 0; j < m; ++j) {
                if (result.need[i][j] > work[j]) {
                    canFinish = false;
                    break;
                }
            }
            if (canFinish) {
                SafetyStep step;
                step.processIndex = i;
                step.processName = getProcName(state, i);
                step.need = result.need[i];
                step.workBefore = work;
                for (std::size_t j = 0; j < m; ++j) {
                    work[j] += state.allocation[i][j];
                }
                step.workAfter = work;
                result.trace.push_back(std::move(step));

                finish[i] = true;
                result.safeSequence.push_back(i);
                progressed = true;
            }
        }
    }

    if (result.safeSequence.size() == n) {
        result.isSafe = true;
        std::ostringstream oss;
        oss << "SAFE STATE: All " << n << " processes can complete without deadlock. Safe sequence: < ";
        for (std::size_t k = 0; k < result.safeSequence.size(); ++k) {
            if (k > 0) {
                oss << " -> ";
            }
            oss << getProcName(state, result.safeSequence[k]);
        }
        oss << " >.";
        result.explanation = oss.str();
        return result;
    }

    // Build detailed conflict explanation for every stalled process.
    result.isSafe = false;
    std::ostringstream summary;
    summary << "UNSAFE STATE: Deadlock risk detected! "
            << (n - result.safeSequence.size()) << " of " << n
            << " process(es) cannot finish with remaining Work=" << formatVector(work) << ".";

    for (std::size_t i = 0; i < n; ++i) {
        if (finish[i]) {
            continue;
        }
        ProcessConflict conflict;
        conflict.processIndex = i;
        conflict.processName = getProcName(state, i);
        conflict.availableAtStop = work;
        conflict.unmetNeed.assign(m, 0);

        for (std::size_t j = 0; j < m; ++j) {
            if (result.need[i][j] > work[j]) {
                conflict.unmetNeed[j] = result.need[i][j] - work[j];

                // Attribute contested resource units to other unfinished processes holding them.
                std::ostringstream holderLine;
                holderLine << getResName(state, j) << " short by " << conflict.unmetNeed[j]
                           << " (need " << result.need[i][j] << ", work " << work[j] << ") - held by: ";
                bool anyHolder = false;
                for (std::size_t h = 0; h < n; ++h) {
                    if (h != i && !finish[h] && state.allocation[h][j] > 0) {
                        if (anyHolder) {
                            holderLine << ", ";
                        }
                        holderLine << getProcName(state, h) << "(" << state.allocation[h][j] << ")";
                        anyHolder = true;
                    }
                }
                if (!anyHolder) {
                    holderLine << "none (insufficient total system instances)";
                }
                conflict.holdersSummary.push_back(holderLine.str());
            }
        }
        result.conflicts.push_back(std::move(conflict));
    }

    result.explanation = summary.str();
    return result;
}

RequestSimulationResult DeadlockAnalyzer::simulateResourceRequest(
    const BankerState& state,
    std::size_t processIndex,
    const std::vector<int>& request) const {
    RequestSimulationResult sim;
    sim.resultingState = state;

    std::string validationError;
    if (!validateState(state, validationError)) {
        sim.validRequest = false;
        sim.reason = validationError;
        return sim;
    }
    if (processIndex >= state.processCount) {
        sim.validRequest = false;
        sim.reason = "Process index out of range.";
        return sim;
    }
    if (request.size() != state.resourceCount) {
        sim.validRequest = false;
        sim.reason = "Request vector length does not match resource count.";
        return sim;
    }

    const auto need = computeNeedMatrix(state);
    for (std::size_t j = 0; j < state.resourceCount; ++j) {
        if (request[j] < 0) {
            sim.validRequest = false;
            sim.reason = "Request value for " + getResName(state, j) + " cannot be negative.";
            return sim;
        }
        if (request[j] > need[processIndex][j]) {
            sim.validRequest = false;
            sim.reason = "DENIED (Invalid): Request by " + getProcName(state, processIndex) +
                         " exceeds remaining Need for " + getResName(state, j) +
                         " (requested " + std::to_string(request[j]) +
                         ", remaining need " + std::to_string(need[processIndex][j]) + ").";
            return sim;
        }
        if (request[j] > state.available[j]) {
            sim.granted = false;
            sim.reason = "WAIT (Insufficient Available): " + getProcName(state, processIndex) +
                         " must wait because " + getResName(state, j) +
                         " has only " + std::to_string(state.available[j]) +
                         " available (requested " + std::to_string(request[j]) + ").";
            sim.safetyCheck = runSafetyCheck(state);
            return sim;
        }
    }

    // Tentatively allocate.
    BankerState candidate = state;
    for (std::size_t j = 0; j < state.resourceCount; ++j) {
        candidate.available[j] -= request[j];
        candidate.allocation[processIndex][j] += request[j];
    }

    sim.safetyCheck = runSafetyCheck(candidate);
    if (sim.safetyCheck.isSafe) {
        sim.granted = true;
        sim.resultingState = std::move(candidate);
        sim.reason = "GRANTED: Request by " + getProcName(state, processIndex) +
                     " " + formatVector(request) + " leaves the system in a SAFE state.";
    } else {
        sim.granted = false;
        sim.resultingState = state; // Rollback!
        sim.reason = "DENIED (Unsafe): Granting " + formatVector(request) + " to " +
                     getProcName(state, processIndex) +
                     " would put the system in an UNSAFE state. Allocation rolled back.";
    }
    return sim;
}

std::vector<BankerPreset> DeadlockAnalyzer::getPresets() const {
    std::vector<BankerPreset> presets;

    // Preset 1: Classic Silberschatz textbook SAFE state (5 processes, 3 resource types)
    {
        BankerState s;
        s.processCount = 5;
        s.resourceCount = 3;
        s.processNames = {"P0", "P1", "P2", "P3", "P4"};
        s.resourceNames = {"A", "B", "C"};
        s.available = {3, 3, 2};
        s.allocation = {
            {0, 1, 0},
            {2, 0, 0},
            {3, 0, 2},
            {2, 1, 1},
            {0, 0, 2}
        };
        s.max = {
            {7, 5, 3},
            {3, 2, 2},
            {9, 0, 2},
            {2, 2, 2},
            {4, 3, 3}
        };
        presets.push_back({
            "Classic Safe State (Silberschatz)",
            "5 processes, 3 resource types (A,B,C). Safe sequence exists (< P1 -> P3 -> P4 -> P0 -> P2 >).",
            std::move(s)
        });
    }

    // Preset 2: Unsafe / circular-wait deadlock state
    {
        BankerState s;
        s.processCount = 4;
        s.resourceCount = 3;
        s.processNames = {"P0", "P1", "P2", "P3"};
        s.resourceNames = {"CPU_Slot", "DB_Lock", "Disk_IO"};
        s.available = {0, 0, 0};
        s.allocation = {
            {1, 0, 1},
            {0, 1, 0},
            {1, 1, 0},
            {0, 0, 1}
        };
        s.max = {
            {1, 1, 1},
            {1, 1, 1},
            {1, 2, 1},
            {1, 0, 2}
        };
        presets.push_back({
            "Unsafe / Deadlock-Prone State",
            "4 processes competing for scarce locks with zero available units; circular hold-and-wait conflict.",
            std::move(s)
        });
    }

    return presets;
}

} // namespace taskguard

