#include "ClippyCore/Storage/HistoryStorage.h"

#include "ClippyCore/Foundation/Files.h"
#include "ClippyCore/Foundation/Log.h"
#include "ClippyCore/Foundation/Text.h"
#include "ClippyCore/Foundation/Time.h"
#include "ClippyCore/Security/KeyVault.h"
#include "ClippyCore/Storage/Database.h"
#include "ClippyCore/Storage/Migrations.h"

#include <format>

namespace clippy::storage
{
namespace
{
/// A key that can never be used (another account's, or damaged) is retired (the file is kept) and a new one
/// is created; the history encrypted with the old key then fails with WrongKeyError and is set aside too.
/// Any other failure, such as the file being locked for a moment, propagates: the key may be fine, and
/// discarding the history over a passing problem would be far worse than failing to start.
security::SecretKey LoadKey(const security::KeyVault& vault)
{
    try
    {
        return vault.LoadOrCreate();
    }
    catch (const security::UnreadableKeyError& error)
    {
        vault.Retire(text::ToUtf16(error.what()));
        return vault.LoadOrCreate();
    }
}

/// Renames the database and its "-wal" and "-shm" files: those belong to the old database too, and a new
/// database must not find them.
void SetAsideDatabase(const std::filesystem::path& file)
{
    const std::wstring suffix = std::format(L"unreadable-{}", NowUnixMillis());
    for (const wchar_t* extension : { L"", L"-wal", L"-shm" })
    {
        std::filesystem::path part = file;
        part += extension;
        files::MoveAside(part, suffix);
    }
    log::Warning(L"The previous history could not be decrypted and was set aside");
}
}  // namespace

// Verifies everything up front, so later Connect() calls can assume a readable, migrated database.
HistoryStorage HistoryStorage::Open(const AppPaths& paths)
{
    const security::KeyVault vault(paths.KeyFile());
    security::SecretKey key = LoadKey(vault);

    bool startedFresh = false;
    try
    {
        ApplyMigrations(*Database::Open(paths.DatabaseFile(), key.Data()));
    }
    catch (const WrongKeyError&)
    {
        SetAsideDatabase(paths.DatabaseFile());
        ApplyMigrations(*Database::Open(paths.DatabaseFile(), key.Data()));
        startedFresh = true;
    }
    return HistoryStorage(paths.DatabaseFile(), std::move(key), startedFresh);
}

HistoryStorage::HistoryStorage(std::filesystem::path databaseFile, security::SecretKey key, bool startedFresh) noexcept
    : m_databaseFile(std::move(databaseFile)), m_key(std::move(key)), m_startedFresh(startedFresh)
{
}

std::unique_ptr<Database> HistoryStorage::Connect() const
{
    auto database = Database::Open(m_databaseFile, m_key.Data());
    ApplyMigrations(*database);
    return database;
}
}  // namespace clippy::storage
