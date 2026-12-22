#pragma once

#include "ClippyCore/Foundation/Error.h"
#include "ClippyCore/Security/SecretKey.h"

#include <filesystem>
#include <optional>

namespace clippy::security
{
/// The key file exists but can never be used: it was protected by another Windows account (or before the
/// account's password was reset by an administrator), or it is damaged. Unlike an I/O error, retrying won't help.
class UnreadableKeyError : public Error
{
public:
    using Error::Error;
};

/// Stores the random 256-bit database key in a file, protected with DPAPI so that only this Windows account can
/// read it. There is no password: unlocking is tied to the Windows sign-in. Nothing is cached; every call reads the
/// file.
///
/// The history must stay unreadable when the files are copied off the machine, restored from a backup or opened by
/// another Windows user. Software already running as the same user is out of scope: it can read the live clipboard
/// anyway.
class KeyVault
{
public:
    /// Bytes of key material (256 bits).
    static constexpr std::size_t kKeySize = 32;

    explicit KeyVault(std::filesystem::path keyFile);

    /// The stored key, or nullopt when none has been created yet. Throws UnreadableKeyError when the file can't be
    /// unwrapped (another Windows account) or holds no valid key (damaged), and clippy::Error when it can't be
    /// read at all (locked, access denied): the key itself may be fine then.
    [[nodiscard]] std::optional<SecretKey> Load() const;

    /// The stored key, creating and storing a fresh random one on first use. Throws as Load() does: an
    /// unreadable key is never replaced silently (Retire() it first).
    [[nodiscard]] SecretKey LoadOrCreate() const;

    /// Renames an unusable key file to "<file>.retired-<Unix ms>" (kept, never deleted) so LoadOrCreate() can
    /// start over, and logs reason. Does nothing when there is no key file or it cannot be renamed.
    void Retire(std::wstring_view reason) const;

private:
    std::filesystem::path m_keyFile;
};
}  // namespace clippy::security
