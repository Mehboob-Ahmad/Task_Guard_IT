#include "platform/Win32ProcessAdapter.h"
#include "common/StringUtils.h"
#include "platform/Win32Handle.h"

#include <windows.h>
#include <psapi.h>
#include <tlhelp32.h>

#include <filesystem>
#include <vector>

namespace taskguard {

namespace {

std::uint64_t fileTimeToUint64(const FILETIME& ft) {
    ULARGE_INTEGER uli{};
    uli.LowPart = ft.dwLowDateTime;
    uli.HighPart = ft.dwHighDateTime;
    return uli.QuadPart;
}

std::string formatWin32Error(DWORD errorCode) {
    if (errorCode == 0) {
        return "Success";
    }
    LPWSTR buffer = nullptr;
    const DWORD size = FormatMessageW(
        FORMAT_MESSAGE_ALLOCATE_BUFFER | FORMAT_MESSAGE_FROM_SYSTEM | FORMAT_MESSAGE_IGNORE_INSERTS,
        nullptr,
        errorCode,
        MAKELANGID(LANG_NEUTRAL, SUBLANG_DEFAULT),
        reinterpret_cast<LPWSTR>(&buffer),
        0,
        nullptr);
    std::string message;
    if (size > 0 && buffer != nullptr) {
        message = StringUtils::trim(StringUtils::wideToUtf8(std::wstring(buffer, size)));
        LocalFree(buffer);
    } else {
        message = "Win32 error code " + std::to_string(errorCode);
    }
    return message;
}

void populateDetailsFromHandle(HANDLE handle, ProcessInfo& info) {
    DWORD exitCode = 0;
    if (GetExitCodeProcess(handle, &exitCode) != 0) {
        info.exitCode = exitCode;
        info.running = (exitCode == STILL_ACTIVE);
    }

    PROCESS_MEMORY_COUNTERS_EX pmc{};
    pmc.cb = sizeof(pmc);
    if (GetProcessMemoryInfo(handle, reinterpret_cast<PROCESS_MEMORY_COUNTERS*>(&pmc), sizeof(pmc)) != 0) {
        info.workingSetBytes = static_cast<std::uint64_t>(pmc.WorkingSetSize);
        info.memoryAccessible = true;
    }

    wchar_t pathBuffer[MAX_PATH * 4]{};
    DWORD pathLen = static_cast<DWORD>(sizeof(pathBuffer) / sizeof(pathBuffer[0]));
    if (QueryFullProcessImageNameW(handle, 0, pathBuffer, &pathLen) != 0 && pathLen > 0) {
        info.fullPath = StringUtils::wideToUtf8(std::wstring(pathBuffer, pathLen));
        if (info.name.empty()) {
            info.name = std::filesystem::path(info.fullPath).filename().string();
        }
    }

    FILETIME creation{}, exitTime{}, kernel{}, user{};
    if (GetProcessTimes(handle, &creation, &exitTime, &kernel, &user) != 0) {
        info.kernelTime100ns = fileTimeToUint64(kernel);
        info.userTime100ns = fileTimeToUint64(user);
    }
}

void enrichProcessInfo(ProcessInfo& info) {
    if (info.pid == 0 || info.pid == 4) {
        info.accessDenied = true;
        return;
    }

    UniqueHandle handle(OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION | PROCESS_VM_READ, FALSE, info.pid));
    if (!handle) {
        const DWORD err = GetLastError();
        if (err == ERROR_ACCESS_DENIED) {
            // Try reduced rights without VM_READ to still read path/exit state when allowed.
            handle.reset(OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, info.pid));
            if (!handle) {
                info.accessDenied = true;
                return;
            }
            info.accessDenied = true; // Memory remains inaccessible
            populateDetailsFromHandle(handle.get(), info);
            return;
        }
        info.accessDenied = true;
        return;
    }

    populateDetailsFromHandle(handle.get(), info);
    if (!info.memoryAccessible) {
        info.accessDenied = true;
    }
}

} // namespace

std::vector<ProcessInfo> Win32ProcessAdapter::enumerateProcesses() {
    std::vector<ProcessInfo> processes;

    UniqueHandle snapshot(CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0));
    if (!snapshot) {
        return processes;
    }

    PROCESSENTRY32W entry{};
    entry.dwSize = sizeof(entry);
    if (Process32FirstW(snapshot.get(), &entry) == 0) {
        return processes;
    }

    do {
        ProcessInfo info;
        info.pid = static_cast<std::uint32_t>(entry.th32ProcessID);
        info.parentPid = static_cast<std::uint32_t>(entry.th32ParentProcessID);
        info.threadCount = static_cast<std::uint32_t>(entry.cntThreads);
        info.name = StringUtils::wideToUtf8(entry.szExeFile);
        info.running = true;

        enrichProcessInfo(info);
        processes.push_back(std::move(info));
    } while (Process32NextW(snapshot.get(), &entry) != 0);

    return processes;
}

std::optional<ProcessInfo> Win32ProcessAdapter::inspectProcess(std::uint32_t pid) {
    // First look up basic metadata from snapshot (name, PPID, threads).
    std::optional<ProcessInfo> found;
    UniqueHandle snapshot(CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0));
    if (snapshot) {
        PROCESSENTRY32W entry{};
        entry.dwSize = sizeof(entry);
        if (Process32FirstW(snapshot.get(), &entry) != 0) {
            do {
                if (static_cast<std::uint32_t>(entry.th32ProcessID) == pid) {
                    ProcessInfo info;
                    info.pid = pid;
                    info.parentPid = static_cast<std::uint32_t>(entry.th32ParentProcessID);
                    info.threadCount = static_cast<std::uint32_t>(entry.cntThreads);
                    info.name = StringUtils::wideToUtf8(entry.szExeFile);
                    info.running = true;
                    enrichProcessInfo(info);
                    found = std::move(info);
                    break;
                }
            } while (Process32NextW(snapshot.get(), &entry) != 0);
        }
    }

    if (found.has_value()) {
        return found;
    }

    // Fallback: try opening directly (useful if process just exited or snapshot missed it).
    UniqueHandle handle(OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION | PROCESS_VM_READ, FALSE, pid));
    if (!handle) {
        handle.reset(OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, pid));
    }
    if (!handle) {
        return std::nullopt;
    }

    ProcessInfo info;
    info.pid = pid;
    populateDetailsFromHandle(handle.get(), info);
    if (info.name.empty()) {
        info.name = "<PID " + std::to_string(pid) + ">";
    }
    return info;
}

bool Win32ProcessAdapter::isProcessRunning(std::uint32_t pid, std::uint32_t& exitCodeOut) {
    exitCodeOut = 0;
    if (pid == 0) {
        return true;
    }

    UniqueHandle handle(OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, pid));
    if (!handle) {
        const DWORD err = GetLastError();
        if (err == ERROR_ACCESS_DENIED) {
            // Process exists but cannot be queried with current privileges.
            return true;
        }
        return false;
    }

    DWORD exitCode = 0;
    if (GetExitCodeProcess(handle.get(), &exitCode) == 0) {
        return false;
    }
    exitCodeOut = static_cast<std::uint32_t>(exitCode);
    return exitCode == STILL_ACTIVE;
}

bool Win32ProcessAdapter::terminateProcess(std::uint32_t pid, std::string& errorOut) {
    if (pid == 0 || pid == 4) {
        errorOut = "Refusing to terminate kernel/system PID " + std::to_string(pid) + ".";
        return false;
    }

    UniqueHandle handle(OpenProcess(PROCESS_TERMINATE | SYNCHRONIZE, FALSE, pid));
    if (!handle) {
        errorOut = "OpenProcess(PROCESS_TERMINATE) failed for PID " + std::to_string(pid) +
                   ": " + formatWin32Error(GetLastError());
        return false;
    }

    if (TerminateProcess(handle.get(), 1) == 0) {
        errorOut = "TerminateProcess failed for PID " + std::to_string(pid) +
                   ": " + formatWin32Error(GetLastError());
        return false;
    }

    WaitForSingleObject(handle.get(), 2000);
    return true;
}

std::optional<std::uint32_t> Win32ProcessAdapter::launchProcess(
    const std::string& executablePath,
    const std::string& arguments,
    std::string& errorOut) {
    if (executablePath.empty()) {
        errorOut = "Executable path is empty.";
        return std::nullopt;
    }

    const std::wstring wideExe = StringUtils::utf8ToWide(executablePath);
    std::wstring commandLine = L"\"" + wideExe + L"\"";
    if (!arguments.empty()) {
        commandLine += L" " + StringUtils::utf8ToWide(arguments);
    }

    std::vector<wchar_t> cmdBuffer(commandLine.begin(), commandLine.end());
    cmdBuffer.push_back(L'\0');

    STARTUPINFOW si{};
    si.cb = sizeof(si);
    PROCESS_INFORMATION pi{};

    const BOOL ok = CreateProcessW(
        wideExe.c_str(),
        cmdBuffer.data(),
        nullptr,
        nullptr,
        FALSE,
        CREATE_NO_WINDOW,
        nullptr,
        nullptr,
        &si,
        &pi);

    if (!ok) {
        errorOut = "CreateProcessW failed: " + formatWin32Error(GetLastError());
        return std::nullopt;
    }

    const std::uint32_t newPid = static_cast<std::uint32_t>(pi.dwProcessId);
    CloseHandle(pi.hThread);
    CloseHandle(pi.hProcess);
    return newPid;
}

std::uint32_t Win32ProcessAdapter::getCurrentPid() const {
    return static_cast<std::uint32_t>(GetCurrentProcessId());
}

std::string Win32ProcessAdapter::getCurrentExecutableDirectory() const {
    wchar_t buffer[MAX_PATH * 4]{};
    const DWORD len = GetModuleFileNameW(
        nullptr, buffer, static_cast<DWORD>(sizeof(buffer) / sizeof(buffer[0])));
    if (len == 0) {
        return ".";
    }
    const std::filesystem::path exePath(std::wstring(buffer, len));
    return exePath.parent_path().string();
}

} // namespace taskguard

