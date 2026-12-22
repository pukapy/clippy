#include "ClippyCore/Security/SecureRandom.h"

#include "ClippyCore/Foundation/Error.h"

#include <bcrypt.h>

#pragma comment(lib, "bcrypt.lib")

namespace clippy::security
{
// BCRYPT_USE_SYSTEM_PREFERRED_RNG needs no algorithm provider handle.
Bytes RandomBytes(std::size_t count)
{
    Bytes bytes(count);
    const NTSTATUS status =
        BCryptGenRandom(nullptr, bytes.data(), static_cast<ULONG>(bytes.size()), BCRYPT_USE_SYSTEM_PREFERRED_RNG);
    if (!BCRYPT_SUCCESS(status))
    {
        ThrowHResult(HRESULT_FROM_NT(status), "BCryptGenRandom");
    }
    return bytes;
}
}  // namespace clippy::security
