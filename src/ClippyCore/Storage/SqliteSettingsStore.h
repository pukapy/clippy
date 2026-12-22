#pragma once

#include "ClippyCore/Domain/ISettingsStore.h"

namespace clippy::storage
{
class Database;

/// ISettingsStore in the settings table of the encrypted history, one key/value row per setting, on a connection
/// that must outlive this object. Save() writes every setting in one transaction; every call holds the connection's
/// lock.
class SqliteSettingsStore final : public ISettingsStore
{
public:
    explicit SqliteSettingsStore(Database& database) noexcept;

    Settings Load() override;
    void Save(const Settings& settings) override;

private:
    Database& m_database;
};
}  // namespace clippy::storage
