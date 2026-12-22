#pragma once

namespace clippy::storage
{
class Database;

/// Brings the versioned schema of the history database (PRAGMA user_version) up to date. Safe when several
/// connections start at once. Throws clippy::Error when a migration fails; that migration is rolled back and later
/// ones are not attempted.
///
/// Migrations are append-only: one that has shipped is never edited, and schema changes arrive as new numbered
/// migrations.
void ApplyMigrations(Database& database);
}  // namespace clippy::storage
