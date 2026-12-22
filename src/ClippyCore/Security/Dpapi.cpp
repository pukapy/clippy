#include "ClippyCore/Security/Dpapi.h"

#include "ClippyCore/Foundation/Error.h"

#include <dpapi.h>

#pragma comment(lib, "crypt32.lib")

namespace clippy::security
{
namespace
{
constexpr wchar_t kDescription[] = L"Clippy database key";

/// Extra entropy, a constant. It adds no secrecy against someone holding this binary, but it stops other software
/// running as the same user from unwrapping the blob with a plain CryptUnprotectData call.
constexpr std::uint8_t kEntropy[] = { 'C', 'l', 'i', 'p', 'p', 'y', '.', 'd', 'b', '-', 'k', 'e', 'y', '.', 'v', '1' };

DATA_BLOB AsBlob(std::span<const std::uint8_t> data) noexcept
{
    return DATA_BLOB{ static_cast<DWORD>(data.size()), const_cast<BYTE*>(data.data()) };
}
}  // namespace

Bytes ProtectForCurrentUser(std::span<const std::uint8_t> plain)
{
    DATA_BLOB input = AsBlob(plain);
    DATA_BLOB entropy = AsBlob(kEntropy);
    DATA_BLOB output{};
    if (!CryptProtectData(&input, kDescription, &entropy, nullptr, nullptr, CRYPTPROTECT_UI_FORBIDDEN, &output))
    {
        ThrowLastWin32Error("CryptProtectData");
    }
    Bytes blob(output.pbData, output.pbData + output.cbData);
    LocalFree(output.pbData);
    return blob;
}

Bytes UnprotectForCurrentUser(std::span<const std::uint8_t> blob)
{
    DATA_BLOB input = AsBlob(blob);
    DATA_BLOB entropy = AsBlob(kEntropy);
    DATA_BLOB output{};
    if (!CryptUnprotectData(&input, nullptr, &entropy, nullptr, nullptr, CRYPTPROTECT_UI_FORBIDDEN, &output))
    {
        ThrowLastWin32Error("CryptUnprotectData");
    }
    Bytes plain(output.pbData, output.pbData + output.cbData);
    SecureZeroMemory(output.pbData, output.cbData);  // DPAPI's buffer holds the plaintext key as well
    LocalFree(output.pbData);
    return plain;
}
}  // namespace clippy::security
