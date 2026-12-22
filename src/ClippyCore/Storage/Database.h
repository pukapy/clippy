#pragma once

#include "ClippyCore/Foundation/Bytes.h"
#include "ClippyCore/Foundation/Error.h"

#include <cstdint>
#include <filesystem>
#include <memory>
#include <mutex>
#include <span>
#include <string>
#include <string_view>

struct sqlite3;
struct sqlite3_stmt;

namespace clippy::storage
{
/// The database file cannot be decrypted with the key: it was encrypted with another one (e.g. under another
/// Windows account) or is not a database at all. SQLite reports both as SQLITE_NOTADB.
class WrongKeyError : public Error
{
public:
    using Error::Error;
};

class Database;

/// A prepared statement. Parameters are bound by 1-based index; columns are read by 0-based index.
///
/// Created by Database::Prepare; it must not outlive its Database. Use it from one thread at a time and, when the
/// connection is shared, hold Database::Lock() from binding until the last row is read. Every failure throws
/// clippy::Error with SQLite's message.
class Statement
{
public:
    Statement(Database& database, std::string_view sql);
    ~Statement();
    Statement(const Statement&) = delete;
    Statement& operator=(const Statement&) = delete;

    /// Bind a copy of the value (text as UTF-8) and return *this, so calls chain.
    Statement& Bind(int index, std::int64_t value);
    Statement& Bind(int index, std::string_view utf8);
    Statement& Bind(int index, std::wstring_view text);

    /// Binds without copying: data must stay alive and unchanged until Reset() or destruction.
    Statement& BindBlob(int index, std::span<const std::uint8_t> data);

    /// Advances to the next row. Returns false when there are no more rows.
    bool Step();

    /// Runs the statement to completion, ignoring any rows.
    void Run();

    /// Makes the statement ready to be bound and run again; clears all bindings.
    void Reset();

    /// Values of the current row, valid after Step() returned true. SQL NULL reads as 0 or empty.
    [[nodiscard]] std::int64_t Int64(int column) const;
    [[nodiscard]] int Int(int column) const;
    [[nodiscard]] std::wstring Text(int column) const;
    [[nodiscard]] std::string Utf8(int column) const;
    [[nodiscard]] Bytes Blob(int column) const;

private:
    void Check(int result) const;

    sqlite3* m_connection = nullptr;
    sqlite3_stmt* m_statement = nullptr;
};

/// A thin RAII layer over one SQLite connection, encrypted with SQLite3 Multiple Ciphers (ChaCha20-Poly1305 pages).
///
/// The raw sqlite3 C API is easy to misuse (finalize, reset, bind lifetimes, transactions). Database, Statement and
/// Transaction make leaks impossible and turn every error into an exception with a readable message.
///
/// The connection runs in SQLite's serialized mode: every call is safe from any thread, and Lock() makes a sequence
/// of calls atomic for other threads.
class Database
{
public:
    /// Opens (or creates) and decrypts the database, then applies the connection settings (WAL journal, secure
    /// delete, foreign keys). Throws WrongKeyError when the key does not match, clippy::Error for anything else.
    /// The schema is left alone: ApplyMigrations brings it up to date.
    [[nodiscard]] static std::unique_ptr<Database> Open(const std::filesystem::path& file,
                                                        std::span<const std::uint8_t> key);
    ~Database();
    Database(const Database&) = delete;
    Database& operator=(const Database&) = delete;

    /// Compiles one statement. Throws clippy::Error for invalid SQL.
    [[nodiscard]] Statement Prepare(std::string_view sql);

    /// Runs one or more statements, ignoring any rows they return.
    void Execute(std::string_view sql);

    /// Rowid of the last INSERT, and rows changed by the last INSERT, UPDATE or DELETE (triggers and cascades not
    /// counted). They describe this connection's last statement: read them under Lock(), right after it.
    [[nodiscard]] std::int64_t LastInsertId() const;
    [[nodiscard]] std::int64_t ChangedRows() const;

    /// Holds the connection for a sequence of calls (a statement and its LastInsertId, a whole transaction).
    /// Recursive: code that holds it may call helpers that lock again.
    [[nodiscard]] std::unique_lock<std::recursive_mutex> Lock();

private:
    explicit Database(sqlite3* connection) noexcept;
    [[nodiscard]] std::string LastError() const;

    friend class Statement;
    sqlite3* m_connection = nullptr;
    std::recursive_mutex m_mutex;
};

/// BEGIN IMMEDIATE ... COMMIT. Rolls back unless Commit() is reached.
///
/// IMMEDIATE takes the write lock up front, waiting (busy timeout) while another connection writes, so a
/// transaction never fails halfway because someone else wrote first. Hold Database::Lock() for its whole life:
/// SQLite has no nested transactions, and the connection may be shared.
class Transaction
{
public:
    explicit Transaction(Database& database);
    ~Transaction();
    Transaction(const Transaction&) = delete;
    Transaction& operator=(const Transaction&) = delete;

    /// Throws clippy::Error when the commit fails; the destructor then rolls back.
    void Commit();

private:
    Database& m_database;
    bool m_committed = false;
};
}  // namespace clippy::storage
