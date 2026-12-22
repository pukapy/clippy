#pragma once

#include "ClippyCore/Foundation/AppPaths.h"
#include "ClippyCore/Security/SecretKey.h"

#include <filesystem>
#include <memory>

namespace clippy::storage
{
class Database;

/// Entry point to the encrypted history: owns the database key for the life of the process and opens connections.
///
/// It also handles the one unrecoverable case: a key or database made by another Windows account (for example after
/// reinstalling Windows) cannot be decrypted. It is moved aside, never deleted, and a fresh history starts.
///
/// Move-only, like the key it holds.
class HistoryStorage
{
public:
    /// Loads (or creates) the key and checks that the history opens. A key that can never be used (another
    /// Windows account's, or a damaged file) is retired, and a history that cannot be decrypted is moved aside;
    /// a fresh history then starts. Nothing is deleted. Throws clippy::Error when the files cannot be read right
    /// now (locked, access denied): the history may well be fine, so it is never set aside over a passing problem.
    [[nodiscard]] static HistoryStorage Open(const AppPaths& paths);

    /// A new connection with the schema up to date; it does not depend on this object afterwards. Use one
    /// connection per thread that does heavy work, opened once: every open runs the cipher's key derivation
    /// (PBKDF2, tens of thousands of rounds). Throws clippy::Error when the database cannot be opened.
    [[nodiscard]] std::unique_ptr<Database> Connect() const;

    /// True when an unreadable history was set aside during Open().
    [[nodiscard]] bool StartedFresh() const noexcept { return m_startedFresh; }

private:
    HistoryStorage(std::filesystem::path databaseFile, security::SecretKey key, bool startedFresh) noexcept;

    std::filesystem::path m_databaseFile;
    security::SecretKey m_key;
    bool m_startedFresh = false;
};
}  // namespace clippy::storage
