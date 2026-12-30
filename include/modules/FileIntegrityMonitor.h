#ifndef TASKGUARD_MODULES_FILE_INTEGRITY_MONITOR_H
#define TASKGUARD_MODULES_FILE_INTEGRITY_MONITOR_H

#include "common/AuditLogger.h"
#include "common/Models.h"
#include "platform/ICryptoProvider.h"

#include <mutex>
#include <optional>
#include <string>
#include <vector>

namespace taskguard {

/**
 * Pure C++17 file-integrity monitor. Stores SHA-256 baseline digests in a
 * lightweight escaped pipe-delimited database (data/integrity_baselines.db).
 */
class FileIntegrityMonitor {
public:
    FileIntegrityMonitor(ICryptoProvider& cryptoProvider,
                         AuditLogger& auditLogger,
                         std::string baselineDbPath = "data/integrity_baselines.db");

    bool loadFromDisk();
    bool saveToDisk() const;

    std::optional<IntegrityRecord> registerBaseline(const std::string& filePath,
                                                    std::string& errorOut);
    bool removeBaseline(const std::string& filePath);
    std::vector<IntegrityRecord> getBaselines() const;

    IntegrityCheckResult verifyFile(const std::string& filePath);
    std::vector<IntegrityCheckResult> verifyAll();
    std::vector<IntegrityCheckResult> getLastResults() const;

private:
    std::string normalizePathKey(const std::string& filePath) const;
    IntegrityCheckResult evaluateRecord(const IntegrityRecord& record) const;
    bool saveToDiskLocked() const;

    ICryptoProvider& cryptoProvider_;
    AuditLogger& auditLogger_;
    std::string baselineDbPath_;

    mutable std::mutex mutex_;
    std::vector<IntegrityRecord> baselines_;
    std::vector<IntegrityCheckResult> lastResults_;
};

} // namespace taskguard

#endif // TASKGUARD_MODULES_FILE_INTEGRITY_MONITOR_H

