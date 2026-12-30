#ifndef TASKGUARD_PLATFORM_WIN32_CRYPTO_ADAPTER_H
#define TASKGUARD_PLATFORM_WIN32_CRYPTO_ADAPTER_H

#include "platform/ICryptoProvider.h"

namespace taskguard {

/**
 * Native Windows CNG (bcrypt.dll) implementation of ICryptoProvider using
 * streaming 64 KB reads to avoid excessive RAM usage on large files.
 */
class Win32CryptoAdapter final : public ICryptoProvider {
public:
    HashResult computeSha256File(const std::string& filePath) override;
};

} // namespace taskguard

#endif // TASKGUARD_PLATFORM_WIN32_CRYPTO_ADAPTER_H

