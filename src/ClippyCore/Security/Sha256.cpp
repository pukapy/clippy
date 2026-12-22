#include "ClippyCore/Security/Sha256.h"

#include "ClippyCore/Foundation/Error.h"

#include <bcrypt.h>

#include <algorithm>

#pragma comment(lib, "bcrypt.lib")

namespace clippy::security
{
namespace
{
void CheckStatus(NTSTATUS status, std::string_view operation)
{
    if (!BCRYPT_SUCCESS(status))
    {
        ThrowHResult(HRESULT_FROM_NT(status), operation);
    }
}
}  // namespace

// The BCRYPT_SHA256_ALG_HANDLE pseudo-handle (Windows 10+) leaves no algorithm provider to open or close.
Sha256::Sha256()
{
    BCRYPT_HASH_HANDLE hash = nullptr;
    CheckStatus(BCryptCreateHash(BCRYPT_SHA256_ALG_HANDLE, &hash, nullptr, 0, nullptr, 0, 0), "BCryptCreateHash");
    m_hash = hash;
}

Sha256::~Sha256()
{
    if (m_hash != nullptr)
    {
        BCryptDestroyHash(m_hash);
    }
}

Sha256& Sha256::Update(std::span<const std::uint8_t> data)
{
    // BCryptHashData takes a 32-bit length; feed very large inputs in chunks.
    constexpr std::size_t kChunk = std::size_t{ 1 } << 30;
    while (!data.empty())
    {
        const auto chunk = data.first(std::min(data.size(), kChunk));
        CheckStatus(BCryptHashData(m_hash, const_cast<PUCHAR>(chunk.data()), static_cast<ULONG>(chunk.size()), 0),
                    "BCryptHashData");
        data = data.subspan(chunk.size());
    }
    return *this;
}

Sha256& Sha256::Update(std::string_view bytes)
{
    return Update(std::span(reinterpret_cast<const std::uint8_t*>(bytes.data()), bytes.size()));
}

Sha256& Sha256::Update(std::wstring_view text)
{
    return Update(std::span(reinterpret_cast<const std::uint8_t*>(text.data()), text.size() * sizeof(wchar_t)));
}

Hash256 Sha256::Finish()
{
    Hash256 digest{};
    CheckStatus(BCryptFinishHash(m_hash, digest.data(), static_cast<ULONG>(digest.size()), 0), "BCryptFinishHash");
    return digest;
}
}  // namespace clippy::security
