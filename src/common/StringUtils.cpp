#include "common/StringUtils.h"

#include <windows.h>

#include <algorithm>
#include <cctype>
#include <chrono>
#include <ctime>
#include <iomanip>
#include <sstream>

namespace taskguard::StringUtils {

std::wstring utf8ToWide(const std::string& utf8) {
    if (utf8.empty()) {
        return {};
    }
    const int required = MultiByteToWideChar(
        CP_UTF8, 0, utf8.data(), static_cast<int>(utf8.size()), nullptr, 0);
    if (required <= 0) {
        return {};
    }
    std::wstring result(static_cast<std::size_t>(required), L'\0');
    MultiByteToWideChar(
        CP_UTF8, 0, utf8.data(), static_cast<int>(utf8.size()), result.data(), required);
    return result;
}

std::string wideToUtf8(const std::wstring& wide) {
    if (wide.empty()) {
        return {};
    }
    const int required = WideCharToMultiByte(
        CP_UTF8, 0, wide.data(), static_cast<int>(wide.size()), nullptr, 0, nullptr, nullptr);
    if (required <= 0) {
        return {};
    }
    std::string result(static_cast<std::size_t>(required), '\0');
    WideCharToMultiByte(
        CP_UTF8, 0, wide.data(), static_cast<int>(wide.size()), result.data(), required, nullptr, nullptr);
    return result;
}

std::string trim(const std::string& text) {
    const auto first = std::find_if_not(text.begin(), text.end(), [](unsigned char ch) {
        return std::isspace(ch) != 0;
    });
    if (first == text.end()) {
        return {};
    }
    const auto last = std::find_if_not(text.rbegin(), text.rend(), [](unsigned char ch) {
        return std::isspace(ch) != 0;
    }).base();
    return std::string(first, last);
}

std::string toLower(std::string text) {
    std::transform(text.begin(), text.end(), text.begin(), [](unsigned char ch) {
        return static_cast<char>(std::tolower(ch));
    });
    return text;
}

bool containsCaseInsensitive(const std::string& haystack, const std::string& needle) {
    if (needle.empty()) {
        return true;
    }
    return toLower(haystack).find(toLower(needle)) != std::string::npos;
}

std::string formatBytes(std::uint64_t bytes) {
    static const char* kUnits[] = {"B", "KB", "MB", "GB", "TB"};
    double value = static_cast<double>(bytes);
    std::size_t unitIndex = 0;
    while (value >= 1024.0 && unitIndex < 4) {
        value /= 1024.0;
        ++unitIndex;
    }
    std::ostringstream oss;
    if (unitIndex == 0) {
        oss << bytes << " " << kUnits[unitIndex];
    } else {
        oss << std::fixed << std::setprecision(2) << value << " " << kUnits[unitIndex];
    }
    return oss.str();
}

std::string formatDuration(std::uint64_t totalSeconds) {
    const std::uint64_t days = totalSeconds / 86400;
    const std::uint64_t hours = (totalSeconds % 86400) / 3600;
    const std::uint64_t minutes = (totalSeconds % 3600) / 60;
    const std::uint64_t seconds = totalSeconds % 60;

    std::ostringstream oss;
    if (days > 0) {
        oss << days << "d ";
    }
    oss << std::setfill('0') << std::setw(2) << hours << ":"
        << std::setw(2) << minutes << ":"
        << std::setw(2) << seconds;
    return oss.str();
}

std::string formatTimestamp(std::int64_t epochSeconds) {
    if (epochSeconds <= 0) {
        return "-";
    }
    std::time_t rawTime = static_cast<std::time_t>(epochSeconds);
    std::tm localTime{};
    localtime_s(&localTime, &rawTime);
    std::ostringstream oss;
    oss << std::put_time(&localTime, "%Y-%m-%d %H:%M:%S");
    return oss.str();
}

std::int64_t currentEpochSeconds() {
    const auto now = std::chrono::system_clock::now();
    return std::chrono::duration_cast<std::chrono::seconds>(now.time_since_epoch()).count();
}

std::string bytesToHex(const std::uint8_t* data, std::size_t length) {
    static const char kHex[] = "0123456789abcdef";
    std::string out;
    out.reserve(length * 2);
    for (std::size_t i = 0; i < length; ++i) {
        out.push_back(kHex[(data[i] >> 4) & 0x0F]);
        out.push_back(kHex[data[i] & 0x0F]);
    }
    return out;
}

std::string escapePipeField(const std::string& value) {
    std::string out;
    out.reserve(value.size());
    for (char ch : value) {
        if (ch == '\\') {
            out += "\\\\";
        } else if (ch == '|') {
            out += "\\|";
        } else if (ch == '\n') {
            out += "\\n";
        } else if (ch == '\r') {
            out += "\\r";
        } else {
            out.push_back(ch);
        }
    }
    return out;
}

std::string unescapePipeField(const std::string& value) {
    std::string out;
    out.reserve(value.size());
    for (std::size_t i = 0; i < value.size(); ++i) {
        if (value[i] == '\\' && i + 1 < value.size()) {
            const char next = value[i + 1];
            if (next == '\\' || next == '|') {
                out.push_back(next);
                ++i;
                continue;
            }
            if (next == 'n') {
                out.push_back('\n');
                ++i;
                continue;
            }
            if (next == 'r') {
                out.push_back('\r');
                ++i;
                continue;
            }
        }
        out.push_back(value[i]);
    }
    return out;
}

std::vector<std::string> splitEscapedPipe(const std::string& line) {
    std::vector<std::string> parts;
    std::string current;
    bool escaped = false;
    for (char ch : line) {
        if (escaped) {
            current.push_back(ch);
            escaped = false;
            continue;
        }
        if (ch == '\\') {
            current.push_back(ch);
            escaped = true;
            continue;
        }
        if (ch == '|') {
            parts.push_back(unescapePipeField(current));
            current.clear();
            continue;
        }
        current.push_back(ch);
    }
    parts.push_back(unescapePipeField(current));
    return parts;
}

std::string taskActionToString(TaskActionType type) {
    switch (type) {
        case TaskActionType::ResourceSnapshot:   return "RESOURCE_SNAPSHOT";
        case TaskActionType::ProcessCountCheck:  return "PROCESS_COUNT_CHECK";
        case TaskActionType::FileIntegrityCheck: return "FILE_INTEGRITY_CHECK";
        case TaskActionType::FaultWatchdogSweep: return "FAULT_WATCHDOG_SWEEP";
        case TaskActionType::CustomMessage:      return "CUSTOM_MESSAGE";
    }
    return "UNKNOWN";
}

std::string taskStatusToString(TaskStatus status) {
    switch (status) {
        case TaskStatus::Pending:   return "PENDING";
        case TaskStatus::Running:   return "RUNNING";
        case TaskStatus::Completed: return "COMPLETED";
        case TaskStatus::Cancelled: return "CANCELLED";
        case TaskStatus::Failed:    return "FAILED";
    }
    return "UNKNOWN";
}

std::string integrityStatusToString(IntegrityStatus status) {
    switch (status) {
        case IntegrityStatus::Intact:    return "INTACT";
        case IntegrityStatus::Modified:  return "MODIFIED";
        case IntegrityStatus::Missing:   return "MISSING";
        case IntegrityStatus::ReadError: return "READ_ERROR";
    }
    return "UNKNOWN";
}

std::string faultTypeToString(FaultType type) {
    switch (type) {
        case FaultType::UnexpectedExit:          return "UNEXPECTED_EXIT";
        case FaultType::MemoryThresholdExceeded: return "MEMORY_THRESHOLD";
        case FaultType::HeartbeatTimeout:        return "HEARTBEAT_TIMEOUT";
    }
    return "UNKNOWN";
}

std::string faultSeverityToString(FaultSeverity severity) {
    switch (severity) {
        case FaultSeverity::Warning:  return "WARNING";
        case FaultSeverity::High:     return "HIGH";
        case FaultSeverity::Critical: return "CRITICAL";
    }
    return "UNKNOWN";
}

std::string recoveryActionToString(RecoveryAction action) {
    switch (action) {
        case RecoveryAction::None:                return "NONE";
        case RecoveryAction::Terminate:           return "TERMINATE";
        case RecoveryAction::Restart:             return "RESTART";
        case RecoveryAction::TerminateAndRestart: return "TERMINATE_AND_RESTART";
    }
    return "UNKNOWN";
}

} // namespace taskguard::StringUtils

