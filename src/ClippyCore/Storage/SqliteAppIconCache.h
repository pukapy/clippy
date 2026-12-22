#pragma once

#include "ClippyCore/Domain/IAppIconCache.h"

namespace clippy::storage
{
class Database;

/// IAppIconCache in the app_icons table of the encrypted history, on a connection that must outlive this object.
/// Keys are executable paths, stored lower-cased, which makes lookups case-insensitive. Every call holds the
/// connection's lock.
class SqliteAppIconCache final : public IAppIconCache
{
public:
    explicit SqliteAppIconCache(Database& database) noexcept;

    bool Contains(std::wstring_view exePath) override;
    std::optional<Bytes> Load(std::wstring_view exePath) override;
    void Save(std::wstring_view exePath, std::span<const std::uint8_t> png) override;

private:
    Database& m_database;
};
}  // namespace clippy::storage
