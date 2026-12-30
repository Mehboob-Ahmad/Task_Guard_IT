/**
 * taskguard_dummy.exe - Controlled test worker for TASKGUARD IT fault
 * detection and confirmation-gated recovery demonstrations (TG-05 & TG-06).
 *
 * Supported flags:
 *   --mode=normal|crash|hang|highmem   (default: normal)
 *   --after=<seconds>                  (delay before simulated crash/hang, default: 2)
 *   --mb=<megabytes>                   (bounded RAM allocation in highmem mode, default: 64)
 *   --heartbeat=<filepath>             (optional heartbeat file updated every 500ms)
 */

#include <chrono>
#include <cstdint>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <string>
#include <thread>
#include <vector>

namespace {

std::int64_t epochNow() {
    return std::chrono::duration_cast<std::chrono::seconds>(
               std::chrono::system_clock::now().time_since_epoch())
        .count();
}

void writeHeartbeat(const std::string& path, const std::string& mode, std::uint64_t beat) {
    if (path.empty()) {
        return;
    }
    std::error_code ec;
    const std::filesystem::path p(path);
    if (p.has_parent_path()) {
        std::filesystem::create_directories(p.parent_path(), ec);
    }
    std::ofstream out{p, std::ios::trunc};
    if (out.is_open()) {
        out << epochNow() << " " << mode << " " << beat << '\n';
    }
}

std::string getFlagValue(const std::string& arg, const std::string& prefix) {
    if (arg.rfind(prefix, 0) == 0) {
        return arg.substr(prefix.size());
    }
    return {};
}

} // namespace

int main(int argc, char* argv[]) {
    std::string mode = "normal";
    int afterSeconds = 2;
    std::size_t allocMB = 64;
    std::string heartbeatPath;

    for (int i = 1; i < argc; ++i) {
        const std::string arg = argv[i];
        if (const std::string v = getFlagValue(arg, "--mode="); !v.empty()) {
            mode = v;
        } else if (const std::string a = getFlagValue(arg, "--after="); !a.empty()) {
            try {
                afterSeconds = std::max(0, std::min(120, std::stoi(a)));
            } catch (...) {
                afterSeconds = 2;
            }
        } else if (const std::string m = getFlagValue(arg, "--mb="); !m.empty()) {
            try {
                allocMB = static_cast<std::size_t>(std::max(1, std::min(512, std::stoi(m))));
            } catch (...) {
                allocMB = 64;
            }
        } else if (const std::string h = getFlagValue(arg, "--heartbeat="); !h.empty()) {
            heartbeatPath = h;
        }
    }

    std::uint64_t beat = 0;
    const auto startTime = std::chrono::steady_clock::now();

    std::vector<std::uint8_t> memoryBallast;
    if (mode == "highmem") {
        // Touch each 4 KB page so Windows commits it to the working set.
        const std::size_t bytes = allocMB * 1024ULL * 1024ULL;
        memoryBallast.resize(bytes, 0x5A);
        for (std::size_t i = 0; i < bytes; i += 4096) {
            memoryBallast[i] = static_cast<std::uint8_t>(i & 0xFF);
        }
    }

    std::cout << "taskguard_dummy running [mode=" << mode << "]" << std::endl;
    writeHeartbeat(heartbeatPath, mode, ++beat);

    while (true) {
        const auto elapsedSec = std::chrono::duration_cast<std::chrono::seconds>(
                                    std::chrono::steady_clock::now() - startTime)
                                    .count();

        if (mode == "crash" && elapsedSec >= afterSeconds) {
            std::cerr << "Simulated crash exiting with code 42." << std::endl;
            return 42;
        }

        if (mode == "hang" && elapsedSec >= afterSeconds) {
            // Stop updating heartbeat to simulate a hung/frozen worker cleanly (0% CPU).
            std::this_thread::sleep_for(std::chrono::seconds(1));
            continue;
        }

        writeHeartbeat(heartbeatPath, mode, ++beat);
        std::this_thread::sleep_for(std::chrono::milliseconds(500));
    }
}

