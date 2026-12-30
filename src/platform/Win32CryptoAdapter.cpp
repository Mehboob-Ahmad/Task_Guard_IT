#include "platform/Win32CryptoAdapter.h"
#include "common/StringUtils.h"
#include "platform/Win32Handle.h"

#include <windows.h>
#include <bcrypt.h>

#include <array>
#include <chrono>
#include <filesystem>
#include <fstream>
#include <vector>

#ifndef BCRYPT_SUCCESS
#define BCRYPT_SUCCESS(Status) (((NTSTATUS)(Status)) >= 0)
#endif

namespace taskguard {

namespace {

constexpr std::size_t kChunkSize = 64 * 1024; // 64 KB streaming buffer

} // namespace

HashResult Win32CryptoAdapter::computeSha256File(const std::string& filePath) {
    HashResult result;
    if (filePath.empty()) {
        result.errorMessage = "File path is empty.";
        return result;
    }

    const std::filesystem::path fsPath(StringUtils::utf8ToWide(filePath));
    std::error_code ec;
    if (!std::filesystem::exists(fsPath, ec) || ec) {
        result.errorMessage = "File does not exist or cannot be accessed.";
        return result;
    }
    if (!std::filesystem::is_regular_file(fsPath, ec) || ec) {
        result.errorMessage = "Path is not a regular file.";
        return result;
    }

    result.fileSizeBytes = static_cast<std::uint64_t>(std::filesystem::file_size(fsPath, ec));
    if (ec) {
        result.errorMessage = "Failed to query file size: " + ec.message();
        return result;
    }

    const auto ftime = std::filesystem::last_write_time(fsPath, ec);
    if (!ec) {
        const auto sysTime = std::chrono::time_point_cast<std::chrono::system_clock::duration>(
            ftime - std::filesystem::file_time_type::clock::now() + std::chrono::system_clock::now());
        result.lastWriteEpoch = std::chrono::duration_cast<std::chrono::seconds>(
            sysTime.time_since_epoch()).count();
    }

    std::ifstream file{fsPath, std::ios::binary};
    if (!file.is_open()) {
        result.errorMessage = "Failed to open file for reading.";
        return result;
    }

    UniqueBCryptAlg algHandle;
    NTSTATUS status = BCryptOpenAlgorithmProvider(
        algHandle.addressOf(), BCRYPT_SHA256_ALGORITHM, nullptr, 0);
    if (!BCRYPT_SUCCESS(status)) {
        result.errorMessage = "BCryptOpenAlgorithmProvider(SHA256) failed.";
        return result;
    }

    DWORD hashObjectSize = 0;
    DWORD cbData = 0;
    status = BCryptGetProperty(
        algHandle.get(),
        BCRYPT_OBJECT_LENGTH,
        reinterpret_cast<PUCHAR>(&hashObjectSize),
        sizeof(DWORD),
        &cbData,
        0);
    if (!BCRYPT_SUCCESS(status) || hashObjectSize == 0) {
        result.errorMessage = "BCryptGetProperty(OBJECT_LENGTH) failed.";
        return result;
    }

    DWORD hashLength = 0;
    status = BCryptGetProperty(
        algHandle.get(),
        BCRYPT_HASH_LENGTH,
        reinterpret_cast<PUCHAR>(&hashLength),
        sizeof(DWORD),
        &cbData,
        0);
    if (!BCRYPT_SUCCESS(status) || hashLength != 32) {
        result.errorMessage = "BCryptGetProperty(HASH_LENGTH) failed.";
        return result;
    }

    std::vector<std::uint8_t> hashObject(hashObjectSize);
    UniqueBCryptHash hashHandle;
    status = BCryptCreateHash(
        algHandle.get(),
        hashHandle.addressOf(),
        hashObject.data(),
        hashObjectSize,
        nullptr,
        0,
        0);
    if (!BCRYPT_SUCCESS(status)) {
        result.errorMessage = "BCryptCreateHash failed.";
        return result;
    }

    std::array<char, kChunkSize> buffer{};
    while (file.good()) {
        file.read(buffer.data(), static_cast<std::streamsize>(buffer.size()));
        const std::streamsize bytesRead = file.gcount();
        if (bytesRead > 0) {
            status = BCryptHashData(
                hashHandle.get(),
                reinterpret_cast<PUCHAR>(buffer.data()),
                static_cast<ULONG>(bytesRead),
                0);
            if (!BCRYPT_SUCCESS(status)) {
                result.errorMessage = "BCryptHashData failed while reading file.";
                return result;
            }
        }
    }

    if (file.bad()) {
        result.errorMessage = "Stream read error occurred while hashing file.";
        return result;
    }

    std::array<std::uint8_t, 32> digest{};
    status = BCryptFinishHash(
        hashHandle.get(), digest.data(), static_cast<ULONG>(digest.size()), 0);
    if (!BCRYPT_SUCCESS(status)) {
        result.errorMessage = "BCryptFinishHash failed.";
        return result;
    }

    result.success = true;
    result.sha256Hex = StringUtils::bytesToHex(digest.data(), digest.size());
    return result;
}

} // namespace taskguard

