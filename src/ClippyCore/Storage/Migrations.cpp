#include "ClippyCore/Storage/Migrations.h"

#include "ClippyCore/Domain/Clip.h"
#include "ClippyCore/Storage/Database.h"

#include <format>
#include <string_view>

namespace clippy::storage
{
namespace
{
/// One schema step: sql runs once, in a transaction that also sets PRAGMA user_version to version.
struct Migration
{
    int version;
    std::string_view sql;
};

// Migration 2's partial index spells the image kind as the literal 2.
static_assert(static_cast<int>(ClipKind::Image) == 2);

/// Append new migrations; never edit one that has shipped.
constexpr Migration kMigrations[] = {
    { 1, R"sql(
                CREATE TABLE clips(
                    id           INTEGER PRIMARY KEY,
                    kind         INTEGER NOT NULL,
                    text         TEXT    NOT NULL DEFAULT '',
                    ocr_text     TEXT    NOT NULL DEFAULT '',
                    preview      TEXT    NOT NULL DEFAULT '',
                    source_exe   TEXT    NOT NULL DEFAULT '',
                    source_path  TEXT    NOT NULL DEFAULT '',
                    source_name  TEXT    NOT NULL DEFAULT '',
                    source_title TEXT    NOT NULL DEFAULT '',
                    content_hash BLOB    NOT NULL UNIQUE,
                    size_bytes   INTEGER NOT NULL DEFAULT 0,
                    width        INTEGER NOT NULL DEFAULT 0,
                    height       INTEGER NOT NULL DEFAULT 0,
                    created_at   INTEGER NOT NULL,
                    last_used_at INTEGER NOT NULL,
                    copy_count   INTEGER NOT NULL DEFAULT 1,
                    pinned       INTEGER NOT NULL DEFAULT 0
                );
                CREATE INDEX clips_by_recency ON clips(last_used_at DESC, id DESC);

                -- Large payloads live apart from clips so listing and searching never touch them.
                CREATE TABLE clip_payloads(
                    id      INTEGER PRIMARY KEY,
                    clip_id INTEGER NOT NULL REFERENCES clips(id) ON DELETE CASCADE,
                    name    TEXT    NOT NULL,
                    data    BLOB    NOT NULL,
                    UNIQUE(clip_id, name)
                );

                -- Contentless trigram index: matches any substring of 3+ characters, stores no text of its own.
                CREATE VIRTUAL TABLE clip_search USING fts5(
                    body, ocr, source,
                    content = '', contentless_delete = 1,
                    tokenize = 'trigram remove_diacritics 1'
                );
                CREATE TRIGGER clips_after_delete AFTER DELETE ON clips BEGIN
                    DELETE FROM clip_search WHERE rowid = old.id;
                END;

                CREATE TABLE app_icons(
                    exe_path TEXT PRIMARY KEY,
                    png      BLOB NOT NULL
                );

                CREATE TABLE settings(
                    key   TEXT PRIMARY KEY,
                    value TEXT NOT NULL
                );
            )sql" },
    { 2, R"sql(
                -- Text recognition (OCR) has run for an image, whether or not it found any text: ocr_text alone
                -- can't tell "nothing found" from "not looked at yet".
                ALTER TABLE clips ADD COLUMN ocr_done INTEGER NOT NULL DEFAULT 0;
                CREATE INDEX clips_awaiting_ocr ON clips(last_used_at DESC) WHERE kind = 2 AND ocr_done = 0;
            )sql" },
};

int SchemaVersion(Database& database)
{
    Statement statement = database.Prepare("PRAGMA user_version;");
    return statement.Step() ? statement.Int(0) : 0;
}
}  // namespace

// Two connections may start at once (UI and capture). BEGIN IMMEDIATE serializes them, and the version is checked
// again inside the transaction, so each migration runs exactly once.
void ApplyMigrations(Database& database)
{
    const auto lock = database.Lock();
    for (const Migration& migration : kMigrations)
    {
        if (SchemaVersion(database) >= migration.version)
        {
            continue;
        }
        // BEGIN IMMEDIATE serializes connections; re-check in case another one migrated while we waited.
        Transaction transaction(database);
        if (SchemaVersion(database) >= migration.version)
        {
            continue;
        }
        database.Execute(migration.sql);
        database.Execute(std::format("PRAGMA user_version = {};", migration.version));
        transaction.Commit();
    }
}
}  // namespace clippy::storage
