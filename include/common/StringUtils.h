#ifndef TASKGUARD_COMMON_STRING_UTILS_H
#define TASKGUARD_COMMON_STRING_UTILS_H

#include "common/Models.h"

#include <cstdint>
#include <string>
#include <vector>

namespace taskguard::StringUtils {

std::wstring utf8ToWide(const std::string& utf8);
std::string wideToUtf8(const std::wstring& wide);

std::string trim(const std::string& text);
std::string toLower(std::string text);
bool containsCaseInsensitive(const std::string& haystack, const std::string& needle);

std::string formatBytes(std::uint64_t bytes);
std::string formatDuration(std::uint64_t totalSeconds);
std::string formatTimestamp(std::int64_t epochSeconds);
std::int64_t currentEpochSeconds();

std::string bytesToHex(const std::uint8_t* data, std::size_t length);

std::string escapePipeField(const std::string& value);
std::string unescapePipeField(const std::string& value);
std::vector<std::string> splitEscapedPipe(const std::string& line);

std::string taskActionToString(TaskActionType type);
std::string taskStatusToString(TaskStatus status);
std::string integrityStatusToString(IntegrityStatus status);
std::string faultTypeToString(FaultType type);
std::string faultSeverityToString(FaultSeverity severity);
std::string recoveryActionToString(RecoveryAction action);

} // namespace taskguard::StringUtils

#endif // TASKGUARD_COMMON_STRING_UTILS_H

