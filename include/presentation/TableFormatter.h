#ifndef TASKGUARD_PRESENTATION_TABLE_FORMATTER_H
#define TASKGUARD_PRESENTATION_TABLE_FORMATTER_H

#include <cstddef>
#include <string>
#include <vector>

namespace taskguard {

enum class Color {
    Default,
    Cyan,
    Green,
    Yellow,
    Red,
    Magenta,
    Gray,
    BoldWhite
};

/**
 * Presentation helper for aligned tables, banners, progress bars, and optional
 * ANSI console colors (with graceful fallback when VT processing is unavailable).
 */
class TableFormatter {
public:
    TableFormatter();

    void enableConsoleFeatures();
    bool colorsEnabled() const noexcept { return ansiEnabled_; }

    std::string colorize(const std::string& text, Color color) const;
    std::string badgeOk(const std::string& label) const;
    std::string badgeWarn(const std::string& label) const;
    std::string badgeError(const std::string& label) const;
    std::string badgeInfo(const std::string& label) const;

    std::string buildBar(double percent, std::size_t width = 28) const;
    std::string truncate(const std::string& text, std::size_t maxWidth) const;
    void printDivider(std::size_t width = 88, char ch = '-') const;
    void printBanner() const;
    void printSectionHeader(const std::string& title) const;

    void printTable(const std::vector<std::string>& headers,
                    const std::vector<std::size_t>& widths,
                    const std::vector<std::vector<std::string>>& rows) const;

private:
    bool ansiEnabled_ = false;
};

} // namespace taskguard

#endif // TASKGUARD_PRESENTATION_TABLE_FORMATTER_H

