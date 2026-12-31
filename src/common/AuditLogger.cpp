#include "common/AuditLogger.h"
#include "common/StringUtils.h"

#include <filesystem>
#include <fstream>

namespace taskguard {

AuditLogger::AuditLogger(std::string logFilePath)
    : logFilePath_(std::move(logFilePath)) {
    std::error_code ec;
    const std::filesystem::path p(logFilePath_);
    if (p.has_parent_path()) {
        std::filesystem::create_directories(p.parent_path(), ec);
    }
}

void AuditLogger::log(const std::string& level,
                      const std::string& source,
                      const std::string& message) {
    std::lock_guard<std::mutex> lock(mutex_);
    std::error_code ec;
    const std::filesystem::path p(logFilePath_);
    if (p.has_parent_path()) {
        std::filesystem::create_directories(p.parent_path(), ec);
    }

    std::ofstream out(p, std::ios::app);
    if (!out.is_open()) {
        return;
    }
    out << "[" << StringUtils::formatTimestamp(StringUtils::currentEpochSeconds()) << "] "
        << "[" << level << "] "
        << "[" << source << "] "
        << message << '\n';
}

void AuditLogger::info(const std::string& source, const std::string& message) {
    log("INFO", source, message);
}

void AuditLogger::warn(const std::string& source, const std::string& message) {
    log("WARN", source, message);
}

void AuditLogger::error(const std::string& source, const std::string& message) {
    log("ERROR", source, message);
}

std::vector<std::string> AuditLogger::readRecentEntries(std::size_t maxLines) const {
    std::lock_guard<std::mutex> lock(mutex_);
    std::vector<std::string> lines;
    std::ifstream in{std::filesystem::path(logFilePath_)};
    if (!in.is_open()) {
        return lines;
    }

    std::string line;
    while (std::getline(in, line)) {
        if (!line.empty() && line.back() == '\r') {
            line.pop_back();
        }
        if (!line.empty()) {
            lines.push_back(line);
        }
    }

    if (lines.size() > maxLines) {
        lines.erase(lines.begin(), lines.end() - static_cast<std::ptrdiff_t>(maxLines));
    }
    return lines;
}

std::string AuditLogger::getLogFilePath() const {
    std::lock_guard<std::mutex> lock(mutex_);
    return logFilePath_;
}

} // namespace taskguard
