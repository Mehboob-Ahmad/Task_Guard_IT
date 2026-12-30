#ifndef TASKGUARD_COMMON_AUDIT_LOGGER_H
#define TASKGUARD_COMMON_AUDIT_LOGGER_H

#include <cstddef>
#include <mutex>
#include <string>
#include <vector>

namespace taskguard {

/**
 * Thread-safe append-only audit logger writing timestamped operational events
 * to disk (default: data/taskguard.log).
 */
class AuditLogger {
public:
    explicit AuditLogger(std::string logFilePath = "data/taskguard.log");

    void log(const std::string& level,
             const std::string& source,
             const std::string& message);

    void info(const std::string& source, const std::string& message);
    void warn(const std::string& source, const std::string& message);
    void error(const std::string& source, const std::string& message);

    std::vector<std::string> readRecentEntries(std::size_t maxLines = 25) const;
    std::string getLogFilePath() const;

private:
    std::string logFilePath_;
    mutable std::mutex mutex_;
};

} // namespace taskguard

#endif // TASKGUARD_COMMON_AUDIT_LOGGER_H

