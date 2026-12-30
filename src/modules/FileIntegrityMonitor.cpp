#include "modules/FileIntegrityMonitor.h"
#include "common/StringUtils.h"

#include <algorithm>
#include <filesystem>
#include <fstream>

namespace taskguard {

FileIntegrityMonitor::FileIntegrityMonitor(ICryptoProvider& cryptoProvider,
                                           AuditLogger& auditLogger,
                                           std::string baselineDbPath)
    : cryptoProvider_(cryptoProvider),
      auditLogger_(auditLogger),
      baselineDbPath_(std::move(baselineDbPath)) {
    loadFromDisk();
}

std::string FileIntegrityMonitor::normalizePathKey(const std::string& filePath) const {
    const std::string trimmed = StringUtils::trim(filePath);
    std::error_code ec;
    const std::filesystem::path absPath = std::filesystem::absolute(std::filesystem::path(trimmed), ec);
    const std::string resolved = ec ? trimmed : absPath.lexically_normal().string();
    return StringUtils::toLower(resolved);
}

bool FileIntegrityMonitor::loadFromDisk() {
    std::lock_guard<std::mutex> lock(mutex_);
    baselines_.clear();

    const std::filesystem::path dbPath(baselineDbPath_);
    std::error_code ec;
    if (!std::filesystem::exists(dbPath, ec)) {
        return true; // No baselines saved yet is normal.
    }

    std::ifstream in{dbPath};
    if (!in.is_open()) {
        return false;
    }

    std::string line;
    while (std::getline(in, line)) {
        if (!line.empty() && line.back() == '\r') {
            line.pop_back();
        }
        if (line.empty()) {
            continue;
        }
        const auto parts = StringUtils::splitEscapedPipe(line);
        if (parts.size() < 5) {
            continue;
        }
        try {
            IntegrityRecord rec;
            rec.filePath = parts[0];
            rec.baselineSha256 = parts[1];
            rec.fileSizeBytes = std::stoull(parts[2]);
            rec.lastWriteEpoch = std::stoll(parts[3]);
            rec.registeredAt = parts[4];
            baselines_.push_back(std::move(rec));
        } catch (const std::exception&) {
            continue;
        }
    }
    return true;
}

bool FileIntegrityMonitor::saveToDisk() const {
    std::lock_guard<std::mutex> lock(mutex_);
    return saveToDiskLocked();
}

bool FileIntegrityMonitor::saveToDiskLocked() const {
    const std::filesystem::path dbPath(baselineDbPath_);
    std::error_code ec;
    if (dbPath.has_parent_path()) {
        std::filesystem::create_directories(dbPath.parent_path(), ec);
    }

    std::ofstream out{dbPath, std::ios::trunc};
    if (!out.is_open()) {
        return false;
    }

    for (const auto& rec : baselines_) {
        out << StringUtils::escapePipeField(rec.filePath) << '|'
            << StringUtils::escapePipeField(rec.baselineSha256) << '|'
            << rec.fileSizeBytes << '|'
            << rec.lastWriteEpoch << '|'
            << StringUtils::escapePipeField(rec.registeredAt) << '\n';
    }
    return out.good();
}

std::optional<IntegrityRecord> FileIntegrityMonitor::registerBaseline(
    const std::string& filePath,
    std::string& errorOut) {
    std::string cleaned = StringUtils::trim(filePath);
    if (cleaned.size() >= 2 && cleaned.front() == '"' && cleaned.back() == '"') {
        cleaned = cleaned.substr(1, cleaned.size() - 2);
    }
    if (cleaned.empty()) {
        errorOut = "File path cannot be empty.";
        return std::nullopt;
    }

    std::error_code ec;
    const std::filesystem::path absPath = std::filesystem::absolute(std::filesystem::path(cleaned), ec);
    const std::string canonicalStr = ec ? cleaned : absPath.lexically_normal().string();

    const HashResult hash = cryptoProvider_.computeSha256File(canonicalStr);
    if (!hash.success) {
        errorOut = hash.errorMessage;
        return std::nullopt;
    }

    IntegrityRecord record;
    record.filePath = canonicalStr;
    record.baselineSha256 = hash.sha256Hex;
    record.fileSizeBytes = hash.fileSizeBytes;
    record.lastWriteEpoch = hash.lastWriteEpoch;
    record.registeredAt = StringUtils::formatTimestamp(StringUtils::currentEpochSeconds());

    const std::string key = normalizePathKey(canonicalStr);
    {
        std::lock_guard<std::mutex> lock(mutex_);
        bool replaced = false;
        for (auto& existing : baselines_) {
            if (normalizePathKey(existing.filePath) == key) {
                existing = record;
                replaced = true;
                break;
            }
        }
        if (!replaced) {
            baselines_.push_back(record);
        }
        if (!saveToDiskLocked()) {
            errorOut = "Baseline computed, but failed to persist database file: " + baselineDbPath_;
            return std::nullopt;
        }
    }

    auditLogger_.info("FileIntegrity",
                      "Registered SHA-256 baseline for '" + record.filePath +
                          "' [" + record.baselineSha256.substr(0, 16) + "...]");
    return record;
}

bool FileIntegrityMonitor::removeBaseline(const std::string& filePath) {
    const std::string key = normalizePathKey(filePath);
    bool removed = false;
    {
        std::lock_guard<std::mutex> lock(mutex_);
        const auto before = baselines_.size();
        baselines_.erase(
            std::remove_if(baselines_.begin(), baselines_.end(), [&](const IntegrityRecord& rec) {
                return normalizePathKey(rec.filePath) == key;
            }),
            baselines_.end());
        removed = (baselines_.size() < before);
        if (removed) {
            saveToDiskLocked();
        }
    }
    if (removed) {
        auditLogger_.info("FileIntegrity", "Removed baseline for '" + filePath + "'.");
    }
    return removed;
}

std::vector<IntegrityRecord> FileIntegrityMonitor::getBaselines() const {
    std::lock_guard<std::mutex> lock(mutex_);
    return baselines_;
}

IntegrityCheckResult FileIntegrityMonitor::evaluateRecord(const IntegrityRecord& record) const {
    IntegrityCheckResult res;
    res.filePath = record.filePath;
    res.baselineSha256 = record.baselineSha256;
    res.baselineSizeBytes = record.fileSizeBytes;

    std::error_code ec;
    if (!std::filesystem::exists(std::filesystem::path(record.filePath), ec)) {
        res.status = IntegrityStatus::Missing;
        res.message = "Tracked file is missing from disk.";
        return res;
    }

    const HashResult current = cryptoProvider_.computeSha256File(record.filePath);
    if (!current.success) {
        res.status = IntegrityStatus::ReadError;
        res.message = current.errorMessage;
        return res;
    }

    res.currentSha256 = current.sha256Hex;
    res.currentSizeBytes = current.fileSizeBytes;

    if (StringUtils::toLower(current.sha256Hex) == StringUtils::toLower(record.baselineSha256)) {
        res.status = IntegrityStatus::Intact;
        res.message = "SHA-256 matches baseline.";
    } else {
        res.status = IntegrityStatus::Modified;
        res.message = "HASH MISMATCH: file contents have changed since baseline.";
    }
    return res;
}

IntegrityCheckResult FileIntegrityMonitor::verifyFile(const std::string& filePath) {
    const std::string key = normalizePathKey(filePath);
    std::optional<IntegrityRecord> found;
    {
        std::lock_guard<std::mutex> lock(mutex_);
        for (const auto& rec : baselines_) {
            if (normalizePathKey(rec.filePath) == key) {
                found = rec;
                break;
            }
        }
    }

    if (!found.has_value()) {
        IntegrityCheckResult res;
        res.filePath = filePath;
        res.status = IntegrityStatus::ReadError;
        res.message = "No baseline registered for this file path.";
        return res;
    }

    const auto result = evaluateRecord(*found);
    if (result.status == IntegrityStatus::Modified || result.status == IntegrityStatus::Missing) {
        auditLogger_.warn("FileIntegrity",
                          "ALERT [" + StringUtils::integrityStatusToString(result.status) + "] " +
                              result.filePath + " - " + result.message);
    } else {
        auditLogger_.info("FileIntegrity",
                          "CHECK [" + StringUtils::integrityStatusToString(result.status) + "] " +
                              result.filePath);
    }
    return result;
}

std::vector<IntegrityCheckResult> FileIntegrityMonitor::verifyAll() {
    std::vector<IntegrityRecord> snapshot;
    {
        std::lock_guard<std::mutex> lock(mutex_);
        snapshot = baselines_;
    }

    std::vector<IntegrityCheckResult> results;
    results.reserve(snapshot.size());
    for (const auto& rec : snapshot) {
        auto r = evaluateRecord(rec);
        if (r.status == IntegrityStatus::Modified || r.status == IntegrityStatus::Missing) {
            auditLogger_.warn("FileIntegrity",
                              "ALERT [" + StringUtils::integrityStatusToString(r.status) + "] " +
                                  r.filePath + " - " + r.message);
        }
        results.push_back(std::move(r));
    }

    {
        std::lock_guard<std::mutex> lock(mutex_);
        lastResults_ = results;
    }
    return results;
}

std::vector<IntegrityCheckResult> FileIntegrityMonitor::getLastResults() const {
    std::lock_guard<std::mutex> lock(mutex_);
    return lastResults_;
}

} // namespace taskguard

