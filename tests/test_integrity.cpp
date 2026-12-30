#include "common/AuditLogger.h"
#include "modules/FileIntegrityMonitor.h"
#include "platform/Win32CryptoAdapter.h"

#include <filesystem>
#include <fstream>
#include <iostream>
#include <string>

void tgAssert(bool condition, const std::string& message, const char* file, int line);
#define TG_ASSERT(cond, msg) tgAssert((cond), (msg), __FILE__, __LINE__)

void runIntegrityTests() {
    std::cout << "  [Test] Win32CryptoAdapter + FileIntegrityMonitor (TG-04)...\n";

    const std::filesystem::path tempDir = std::filesystem::temp_directory_path() / "taskguard_test_fim";
    std::error_code ec;
    std::filesystem::remove_all(tempDir, ec);
    std::filesystem::create_directories(tempDir, ec);

    const std::filesystem::path sampleFile = tempDir / "sample.txt";
    const std::filesystem::path dbFile = tempDir / "baselines.db";
    const std::filesystem::path logFile = tempDir / "audit.log";

    // Write exact NIST SHA-256 test vector input "abc".
    {
        std::ofstream out{sampleFile, std::ios::binary};
        out.write("abc", 3);
    }

    taskguard::Win32CryptoAdapter crypto;
    taskguard::AuditLogger logger(logFile.string());

    const auto nist = crypto.computeSha256File(sampleFile.string());
    TG_ASSERT(nist.success, "CNG SHA-256 hashing should succeed");
    TG_ASSERT(nist.sha256Hex == "ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad",
              "SHA-256('abc') must match NIST test vector");

    // Register baseline and verify INTACT.
    {
        taskguard::FileIntegrityMonitor fim(crypto, logger, dbFile.string());
        std::string err;
        const auto rec = fim.registerBaseline(sampleFile.string(), err);
        TG_ASSERT(rec.has_value(), "registerBaseline should succeed: " + err);

        const auto intact = fim.verifyFile(sampleFile.string());
        TG_ASSERT(intact.status == taskguard::IntegrityStatus::Intact, "Unmodified file must be INTACT");
    }

    // Reload from disk in a fresh instance and verify modification detection.
    {
        taskguard::FileIntegrityMonitor fimReloaded(crypto, logger, dbFile.string());
        TG_ASSERT(fimReloaded.getBaselines().size() == 1, "Reloaded DB should contain 1 baseline");

        {
            std::ofstream out{sampleFile, std::ios::binary | std::ios::trunc};
            out << "abc_tampered";
        }

        const auto modified = fimReloaded.verifyFile(sampleFile.string());
        TG_ASSERT(modified.status == taskguard::IntegrityStatus::Modified,
                  "Tampered file must be detected as MODIFIED");

        // Remove file and verify MISSING.
        std::filesystem::remove(sampleFile, ec);
        const auto missing = fimReloaded.verifyFile(sampleFile.string());
        TG_ASSERT(missing.status == taskguard::IntegrityStatus::Missing,
                  "Deleted file must be detected as MISSING");

        TG_ASSERT(fimReloaded.removeBaseline(sampleFile.string()), "removeBaseline should succeed");
        TG_ASSERT(fimReloaded.getBaselines().empty(), "Baseline list should be empty after removal");
    }

    std::filesystem::remove_all(tempDir, ec);
}

