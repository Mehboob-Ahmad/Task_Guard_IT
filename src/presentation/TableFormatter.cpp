#include "presentation/TableFormatter.h"

#include <windows.h>

#include <algorithm>
#include <cmath>
#include <iomanip>
#include <iostream>
#include <sstream>

namespace taskguard {

TableFormatter::TableFormatter() = default;

void TableFormatter::enableConsoleFeatures() {
    SetConsoleOutputCP(CP_UTF8);
    SetConsoleCP(CP_UTF8);

    HANDLE hOut = GetStdHandle(STD_OUTPUT_HANDLE);
    if (hOut == INVALID_HANDLE_VALUE || hOut == nullptr) {
        ansiEnabled_ = false;
        return;
    }

    DWORD mode = 0;
    if (GetConsoleMode(hOut, &mode) != 0) {
        const DWORD vtMode = mode | ENABLE_VIRTUAL_TERMINAL_PROCESSING;
        if (SetConsoleMode(hOut, vtMode) != 0) {
            ansiEnabled_ = true;
            return;
        }
    }
    ansiEnabled_ = false;
}

std::string TableFormatter::colorize(const std::string& text, Color color) const {
    if (!ansiEnabled_ || color == Color::Default) {
        return text;
    }
    const char* code = "";
    switch (color) {
        case Color::Cyan:      code = "\033[36m"; break;
        case Color::Green:     code = "\033[32m"; break;
        case Color::Yellow:    code = "\033[33m"; break;
        case Color::Red:       code = "\033[31m"; break;
        case Color::Magenta:   code = "\033[35m"; break;
        case Color::Gray:      code = "\033[90m"; break;
        case Color::BoldWhite: code = "\033[1;37m"; break;
        case Color::Default:   return text;
    }
    return std::string(code) + text + "\033[0m";
}

std::string TableFormatter::badgeOk(const std::string& label) const {
    return colorize("[" + label + "]", Color::Green);
}

std::string TableFormatter::badgeWarn(const std::string& label) const {
    return colorize("[" + label + "]", Color::Yellow);
}

std::string TableFormatter::badgeError(const std::string& label) const {
    return colorize("[" + label + "]", Color::Red);
}

std::string TableFormatter::badgeInfo(const std::string& label) const {
    return colorize("[" + label + "]", Color::Cyan);
}

std::string TableFormatter::buildBar(double percent, std::size_t width) const {
    const double clamped = std::max(0.0, std::min(100.0, percent));
    const std::size_t filled = static_cast<std::size_t>(
        std::llround((clamped / 100.0) * static_cast<double>(width)));
    std::string bar = "[";
    bar.append(filled, '#');
    bar.append(width - filled, '.');
    bar.push_back(']');

    if (clamped >= 85.0) {
        return colorize(bar, Color::Red);
    }
    if (clamped >= 60.0) {
        return colorize(bar, Color::Yellow);
    }
    return colorize(bar, Color::Green);
}

std::string TableFormatter::truncate(const std::string& text, std::size_t maxWidth) const {
    if (text.size() <= maxWidth) {
        return text;
    }
    if (maxWidth <= 3) {
        return text.substr(0, maxWidth);
    }
    return text.substr(0, maxWidth - 3) + "...";
}

void TableFormatter::printDivider(std::size_t width, char ch) const {
    std::cout << colorize(std::string(width, ch), Color::Gray) << '\n';
}

void TableFormatter::printBanner() const {
    std::cout << '\n';
    printDivider(88, '=');
    std::cout << colorize("  TASKGUARD IT  -  Intelligent Process Monitoring, Fault Detection & Recovery System",
                          Color::BoldWhite)
              << '\n';
    std::cout << colorize("  MONITOR  *  MANAGE  *  RECOVER", Color::Cyan)
              << "    |    Operating Systems Lab (B) / SCIT\n";
    std::cout << colorize("  Team: Mehboob Ahmad Sadiq | Asaad Sidiqqui | Hadiya Farrukh   "
                          "Supervisor: Sir Nauman Abdul Rauf", Color::Gray)
              << '\n';
    printDivider(88, '=');
}

void TableFormatter::printSectionHeader(const std::string& title) const {
    std::cout << '\n';
    printDivider(88, '=');
    std::cout << colorize("  " + title, Color::Cyan) << '\n';
    printDivider(88, '-');
}

void TableFormatter::printTable(const std::vector<std::string>& headers,
                                const std::vector<std::size_t>& widths,
                                const std::vector<std::vector<std::string>>& rows) const {
    if (headers.size() != widths.size()) {
        return;
    }

    std::size_t totalWidth = 0;
    for (std::size_t w : widths) {
        totalWidth += w + 3;
    }

    std::ostringstream headerLine;
    for (std::size_t i = 0; i < headers.size(); ++i) {
        headerLine << std::left << std::setw(static_cast<int>(widths[i]))
                   << truncate(headers[i], widths[i]);
        if (i + 1 < headers.size()) {
            headerLine << " | ";
        }
    }
    std::cout << colorize(headerLine.str(), Color::BoldWhite) << '\n';
    printDivider(totalWidth > 3 ? totalWidth - 3 : 40, '-');

    for (const auto& row : rows) {
        for (std::size_t i = 0; i < widths.size(); ++i) {
            const std::string cell = (i < row.size()) ? row[i] : "";
            std::cout << std::left << std::setw(static_cast<int>(widths[i]))
                      << truncate(cell, widths[i]);
            if (i + 1 < widths.size()) {
                std::cout << " | ";
            }
        }
        std::cout << '\n';
    }
}

} // namespace taskguard

