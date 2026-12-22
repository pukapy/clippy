#include "ClippyCore/Storage/Database.h"

#include "ClippyCore/Foundation/Log.h"
#include "ClippyCore/Foundation/Text.h"

#include <sqlite3mc/sqlite3mc_amalgamation.h>

#include <chrono>
#include <format>

namespace clippy::storage
{
namespace
{
/// How long a connection waits for another connection's write lock before failing with SQLITE_BUSY.
constexpr std::chrono::milliseconds kBusyTimeout{ 5000 };

/// Applied to every connection.
constexpr std::string_view kConnectionPragmas = R"sql(
            PRAGMA auto_vacuum = INCREMENTAL;  -- only takes effect on a brand-new file
            PRAGMA journal_mode = WAL;
            PRAGMA synchronous = NORMAL;
            PRAGMA foreign_keys = ON;
            PRAGMA secure_delete = ON;          -- deleted clips are overwritten, not just unlinked
        )sql";
}  // namespace

Statement::Statement(Database& database, std::string_view sql) : m_connection(database.m_connection)
{
    const int result =
        sqlite3_prepare_v2(m_connection, sql.data(), static_cast<int>(sql.size()), &m_statement, nullptr);
    if (result != SQLITE_OK)
    {
        throw Error(std::format("Prepare SQL: {}", sqlite3_errmsg(m_connection)));
    }
}

Statement::~Statement()
{
    sqlite3_finalize(m_statement);
}

Statement& Statement::Bind(int index, std::int64_t value)
{
    Check(sqlite3_bind_int64(m_statement, index, value));
    return *this;
}

Statement& Statement::Bind(int index, std::string_view utf8)
{
    Check(sqlite3_bind_text64(m_statement, index, utf8.data(), utf8.size(), SQLITE_TRANSIENT, SQLITE_UTF8));
    return *this;
}

Statement& Statement::Bind(int index, std::wstring_view text)
{
    return Bind(index, std::string_view(text::ToUtf8(text)));
}

Statement& Statement::BindBlob(int index, std::span<const std::uint8_t> data)
{
    // A null pointer would bind SQL NULL; an empty span must stay an empty BLOB.
    const void* bytes = data.empty() ? static_cast<const void*>("") : data.data();
    Check(sqlite3_bind_blob64(m_statement, index, bytes, data.size(), SQLITE_STATIC));
    return *this;
}

bool Statement::Step()
{
    const int result = sqlite3_step(m_statement);
    if (result == SQLITE_ROW)
    {
        return true;
    }
    if (result == SQLITE_DONE)
    {
        return false;
    }
    throw Error(std::format("Run SQL: {}", sqlite3_errmsg(m_connection)));
}

void Statement::Run()
{
    while (Step())
    {
    }
}

void Statement::Reset()
{
    // sqlite3_reset returns the last step's error again; Step() has already thrown it.
    sqlite3_reset(m_statement);
    sqlite3_clear_bindings(m_statement);
}

std::int64_t Statement::Int64(int column) const
{
    return sqlite3_column_int64(m_statement, column);
}

int Statement::Int(int column) const
{
    return sqlite3_column_int(m_statement, column);
}

std::wstring Statement::Text(int column) const
{
    return text::ToUtf16(Utf8(column));
}

std::string Statement::Utf8(int column) const
{
    const auto* value = reinterpret_cast<const char*>(sqlite3_column_text(m_statement, column));
    const int size = sqlite3_column_bytes(m_statement, column);
    return value != nullptr ? std::string(value, static_cast<std::size_t>(size)) : std::string();
}

Bytes Statement::Blob(int column) const
{
    const auto* value = static_cast<const std::uint8_t*>(sqlite3_column_blob(m_statement, column));
    const int size = sqlite3_column_bytes(m_statement, column);
    return value != nullptr ? Bytes(value, value + size) : Bytes();
}

void Statement::Check(int result) const
{
    if (result != SQLITE_OK)
    {
        throw Error(std::format("Bind SQL parameter: {}", sqlite3_errmsg(m_connection)));
    }
}

// Opening order matters: the key is set before the first read, and a probe query then tells a wrong key
// (SQLITE_NOTADB) apart from any other failure.
std::unique_ptr<Database> Database::Open(const std::filesystem::path& file, std::span<const std::uint8_t> key)
{
    sqlite3* connection = nullptr;
    const int opened = sqlite3_open_v2(text::ToUtf8(file.wstring()).c_str(), &connection,
                                       SQLITE_OPEN_READWRITE | SQLITE_OPEN_CREATE | SQLITE_OPEN_FULLMUTEX, nullptr);
    std::unique_ptr<Database> database(new Database(connection));  // owns the handle even if opening failed
    if (opened != SQLITE_OK)
    {
        throw Error(std::format("Open {}: {}", text::ToUtf8(file.wstring()), database->LastError()));
    }

    if (sqlite3_key_v2(connection, "main", key.data(), static_cast<int>(key.size())) != SQLITE_OK)
    {
        throw Error(std::format("Set the database key: {}", database->LastError()));
    }
    // The UI and the capture thread each have a connection: wait for each other's writes instead of failing.
    sqlite3_busy_timeout(connection, static_cast<int>(kBusyTimeout.count()));

    // The first real read fails with SQLITE_NOTADB when the key is wrong (or the file is not a Clippy database).
    const int probe = sqlite3_exec(connection, "SELECT count(*) FROM sqlite_master;", nullptr, nullptr, nullptr);
    if (probe == SQLITE_NOTADB)
    {
        throw WrongKeyError("The history cannot be decrypted with this key: " + text::ToUtf8(file.wstring()));
    }
    if (probe != SQLITE_OK)
    {
        throw Error(std::format("Read {}: {}", text::ToUtf8(file.wstring()), database->LastError()));
    }

    database->Execute(kConnectionPragmas);
    return database;
}

Database::Database(sqlite3* connection) noexcept : m_connection(connection)
{
}

Database::~Database()
{
    sqlite3_close_v2(m_connection);
}

Statement Database::Prepare(std::string_view sql)
{
    return Statement(*this, sql);
}

void Database::Execute(std::string_view sql)
{
    char* message = nullptr;
    const std::string statements(sql);
    if (sqlite3_exec(m_connection, statements.c_str(), nullptr, nullptr, &message) != SQLITE_OK)
    {
        const std::string reason = message != nullptr ? message : LastError();
        sqlite3_free(message);
        throw Error("Run SQL: " + reason);
    }
}

std::int64_t Database::LastInsertId() const
{
    return sqlite3_last_insert_rowid(m_connection);
}

std::int64_t Database::ChangedRows() const
{
    return sqlite3_changes64(m_connection);
}

std::unique_lock<std::recursive_mutex> Database::Lock()
{
    return std::unique_lock(m_mutex);
}

std::string Database::LastError() const
{
    return m_connection != nullptr ? sqlite3_errmsg(m_connection) : "out of memory";
}

Transaction::Transaction(Database& database) : m_database(database)
{
    m_database.Execute("BEGIN IMMEDIATE;");
}

Transaction::~Transaction()
{
    if (!m_committed)
    {
        try
        {
            m_database.Execute("ROLLBACK;");
        }
        catch (const std::exception& error)
        {
            // SQLite rolls back an open transaction when the connection closes, so the failure is only reported.
            log::Exception(L"Roll back a transaction", error);
        }
    }
}

void Transaction::Commit()
{
    m_database.Execute("COMMIT;");
    m_committed = true;
}
}  // namespace clippy::storage
