#ifndef TASKGUARD_PLATFORM_ICRYPTO_PROVIDER_H
#define TASKGUARD_PLATFORM_ICRYPTO_PROVIDER_H

#include "common/Models.h"

#include <string>

namespace taskguard {

/**
 * Abstract cryptographic interface for streaming SHA-256 file hashing.
 */
class ICryptoProvider {
public:
    virtual ~ICryptoProvider() = default;

    virtual HashResult computeSha256File(const std::string& filePath) = 0;
};

} // namespace taskguard

#endif // TASKGUARD_PLATFORM_ICRYPTO_PROVIDER_H

