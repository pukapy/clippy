#include "ClippyCore/Storage/SqliteAppIconCache.h"

#include "ClippyCore/Foundation/Text.h"
#include "ClippyCore/Storage/Database.h"

namespace clippy::storage
{
SqliteAppIconCache::SqliteAppIconCache(Database& database) noexcept : m_database(database)
{
}

bool SqliteAppIconCache::Contains(std::wstring_view exePath)
{
    const auto lock = m_database.Lock();
    Statement statement = m_database.Prepare("SELECT 1 FROM app_icons WHERE exe_path = ?;");
    statement.Bind(1, text::ToLower(exePath));
    return statement.Step();
}

std::optional<Bytes> SqliteAppIconCache::Load(std::wstring_view exePath)
{
    const auto lock = m_database.Lock();
    Statement statement = m_database.Prepare("SELECT png FROM app_icons WHERE exe_path = ?;");
    statement.Bind(1, text::ToLower(exePath));
    if (!statement.Step())
    {
        return std::nullopt;
    }
    return statement.Blob(0);
}

// One row per executable; INSERT OR REPLACE keeps it idempotent.
void SqliteAppIconCache::Save(std::wstring_view exePath, std::span<const std::uint8_t> png)
{
    const auto lock = m_database.Lock();
    m_database.Prepare("INSERT OR REPLACE INTO app_icons(exe_path, png) VALUES(?, ?);")
        .Bind(1, text::ToLower(exePath))
        .BindBlob(2, png)
        .Run();
}
}  // namespace clippy::storage
