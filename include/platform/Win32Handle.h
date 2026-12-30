#ifndef TASKGUARD_PLATFORM_WIN32_HANDLE_H
#define TASKGUARD_PLATFORM_WIN32_HANDLE_H

#include <windows.h>
#include <bcrypt.h>

#include <utility>

namespace taskguard {

/**
 * Move-only RAII wrapper for Win32 HANDLE objects.
 */
class UniqueHandle {
public:
    UniqueHandle() noexcept = default;
    explicit UniqueHandle(HANDLE handle) noexcept : handle_(handle) {}

    ~UniqueHandle() noexcept { reset(); }

    UniqueHandle(const UniqueHandle&) = delete;
    UniqueHandle& operator=(const UniqueHandle&) = delete;

    UniqueHandle(UniqueHandle&& other) noexcept
        : handle_(std::exchange(other.handle_, nullptr)) {}

    UniqueHandle& operator=(UniqueHandle&& other) noexcept {
        if (this != &other) {
            reset(std::exchange(other.handle_, nullptr));
        }
        return *this;
    }

    HANDLE get() const noexcept { return handle_; }

    explicit operator bool() const noexcept {
        return handle_ != nullptr && handle_ != INVALID_HANDLE_VALUE;
    }

    HANDLE release() noexcept {
        return std::exchange(handle_, nullptr);
    }

    void reset(HANDLE newHandle = nullptr) noexcept {
        if (handle_ != nullptr && handle_ != INVALID_HANDLE_VALUE) {
            CloseHandle(handle_);
        }
        handle_ = newHandle;
    }

private:
    HANDLE handle_ = nullptr;
};

/**
 * Move-only RAII wrapper for CNG BCRYPT_ALG_HANDLE.
 */
class UniqueBCryptAlg {
public:
    UniqueBCryptAlg() noexcept = default;
    explicit UniqueBCryptAlg(BCRYPT_ALG_HANDLE handle) noexcept : handle_(handle) {}

    ~UniqueBCryptAlg() noexcept { reset(); }

    UniqueBCryptAlg(const UniqueBCryptAlg&) = delete;
    UniqueBCryptAlg& operator=(const UniqueBCryptAlg&) = delete;

    UniqueBCryptAlg(UniqueBCryptAlg&& other) noexcept
        : handle_(std::exchange(other.handle_, nullptr)) {}

    UniqueBCryptAlg& operator=(UniqueBCryptAlg&& other) noexcept {
        if (this != &other) {
            reset(std::exchange(other.handle_, nullptr));
        }
        return *this;
    }

    BCRYPT_ALG_HANDLE get() const noexcept { return handle_; }
    BCRYPT_ALG_HANDLE* addressOf() noexcept { return &handle_; }
    explicit operator bool() const noexcept { return handle_ != nullptr; }

    void reset(BCRYPT_ALG_HANDLE newHandle = nullptr) noexcept {
        if (handle_ != nullptr) {
            BCryptCloseAlgorithmProvider(handle_, 0);
        }
        handle_ = newHandle;
    }

private:
    BCRYPT_ALG_HANDLE handle_ = nullptr;
};

/**
 * Move-only RAII wrapper for CNG BCRYPT_HASH_HANDLE.
 */
class UniqueBCryptHash {
public:
    UniqueBCryptHash() noexcept = default;
    explicit UniqueBCryptHash(BCRYPT_HASH_HANDLE handle) noexcept : handle_(handle) {}

    ~UniqueBCryptHash() noexcept { reset(); }

    UniqueBCryptHash(const UniqueBCryptHash&) = delete;
    UniqueBCryptHash& operator=(const UniqueBCryptHash&) = delete;

    UniqueBCryptHash(UniqueBCryptHash&& other) noexcept
        : handle_(std::exchange(other.handle_, nullptr)) {}

    UniqueBCryptHash& operator=(UniqueBCryptHash&& other) noexcept {
        if (this != &other) {
            reset(std::exchange(other.handle_, nullptr));
        }
        return *this;
    }

    BCRYPT_HASH_HANDLE get() const noexcept { return handle_; }
    BCRYPT_HASH_HANDLE* addressOf() noexcept { return &handle_; }
    explicit operator bool() const noexcept { return handle_ != nullptr; }

    void reset(BCRYPT_HASH_HANDLE newHandle = nullptr) noexcept {
        if (handle_ != nullptr) {
            BCryptDestroyHash(handle_);
        }
        handle_ = newHandle;
    }

private:
    BCRYPT_HASH_HANDLE handle_ = nullptr;
};

} // namespace taskguard

#endif // TASKGUARD_PLATFORM_WIN32_HANDLE_H

