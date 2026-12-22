#include "ClippyCore/Security/KeyVault.h"

#include "ClippyCore/Foundation/Files.h"
#include "ClippyCore/Foundation/Log.h"
#include "ClippyCore/Foundation/Text.h"
#include "ClippyCore/Foundation/Time.h"
#include "ClippyCore/Security/Dpapi.h"
#include "ClippyCore/Security/SecureRandom.h"

#include <format>

namespace clippy::security
{
namespace
{
/// DPAPI refuses data protected by another account; that is final, so it becomes an UnreadableKeyError.
/// The unwrapped bytes go straight into a SecretKey, so no unprotected copy is left behind.
SecretKey Unwrap(const Bytes& wrapped, const std::filesystem::path& keyFile)
{
    try
    {
        return SecretKey(UnprotectForCurrentUser(wrapped));
    }
    catch (const Error& error)
    {
        throw UnreadableKeyError(std::format("Decrypt {}: {}", text::ToUtf8(keyFile.wstring()), error.what()));
    }
}
}  // namespace

KeyVault::KeyVault(std::filesystem::path keyFile) : m_keyFile(std::move(keyFile))
{
}

std::optional<SecretKey> KeyVault::Load() const
{
    if (!std::filesystem::exists(m_keyFile))
    {
        return std::nullopt;
    }
    SecretKey key = Unwrap(files::ReadAll(m_keyFile), m_keyFile);  // a read error propagates as is
    if (key.Data().size() != kKeySize)
    {
        throw UnreadableKeyError("The key file is damaged: " + text::ToUtf8(m_keyFile.wstring()));
    }
    return key;
}

// The key file is created once and never rewritten; Retire() renames it instead of deleting it.
SecretKey KeyVault::LoadOrCreate() const
{
    if (auto existing = Load())
    {
        return std::move(*existing);
    }
    SecretKey key(RandomBytes(kKeySize));
    files::WriteAtomically(m_keyFile, ProtectForCurrentUser(key.Data()));
    log::Info(L"Created a new database key");
    return key;
}

void KeyVault::Retire(std::wstring_view reason) const
{
    if (files::MoveAside(m_keyFile, std::format(L"retired-{}", NowUnixMillis())))
    {
        log::Warning(std::format(L"Retired the database key: {}", reason));
    }
}
}  // namespace clippy::security
