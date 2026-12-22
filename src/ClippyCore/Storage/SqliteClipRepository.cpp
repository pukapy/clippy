#include "ClippyCore/Storage/SqliteClipRepository.h"

#include "ClippyCore/Foundation/Text.h"
#include "ClippyCore/Storage/Database.h"

#include <algorithm>
#include <format>

namespace clippy::storage
{
namespace
{
/// Only this much of a clip's text goes into the search index; the full text is always stored.
constexpr std::size_t kMaxIndexedChars = std::size_t{ 256 } * 1024;

/// The trigram index needs words of at least this many characters; shorter words fall back to LIKE.
constexpr std::size_t kMinIndexedWord = 3;

/// Trimming frees a little more than needed so it does not run again on the very next clip.
constexpr std::int64_t kTrimHeadroomDivisor = 10;

/// A safety stop in case the size estimates never converge.
constexpr int kMaxTrimRounds = 32;

/// octet_length() reads a value's size from the row header, without loading the (possibly huge) text itself.
constexpr std::string_view kRecordColumns =
    "c.id, c.kind, c.preview, c.source_exe, c.source_path, c.source_name, c.source_title, c.size_bytes, "
    "c.width, c.height, c.created_at, c.last_used_at, c.copy_count, c.pinned, octet_length(c.text), "
    "substr(c.ocr_text, 1, 300)";

// The queries below spell ClipKind's stored values as literals. The image kind's must also match the partial
// index clips_awaiting_ocr (Migrations.cpp), or SQLite won't use it.
static_assert(static_cast<int>(ClipKind::Text) == 1);
static_assert(static_cast<int>(ClipKind::Image) == 2);
static_assert(static_cast<int>(ClipKind::Files) == 3);

ClipRecord ReadRecord(const Statement& row)
{
    ClipRecord record;
    record.id = row.Int64(0);
    record.kind = static_cast<ClipKind>(row.Int(1));
    record.preview = row.Text(2);
    record.source = { row.Text(3), row.Text(4), row.Text(5), row.Text(6) };
    record.sizeBytes = row.Int64(7);
    record.width = row.Int(8);
    record.height = row.Int(9);
    record.createdAt = row.Int64(10);
    record.lastUsedAt = row.Int64(11);
    record.copyCount = row.Int(12);
    record.pinned = row.Int(13) != 0;
    record.textBytes = row.Int64(14);
    record.recognizedText = row.Text(15);
    return record;
}

/// A quoted FTS5 phrase: with the trigram tokenizer it matches the word anywhere in the text.
std::string FtsPhrase(std::string_view word)
{
    std::string phrase = "\"";
    for (const char ch : word)
    {
        phrase += ch;
        if (ch == '"')
        {
            phrase += '"';
        }
    }
    return phrase + '"';
}

/// A LIKE pattern matching the word anywhere, with %, _ and \ escaped (used with ESCAPE '\').
std::string LikePattern(std::string_view word)
{
    std::string pattern = "%";
    for (const char ch : word)
    {
        if (ch == '%' || ch == '_' || ch == '\\')
        {
            pattern += '\\';
        }
        pattern += ch;
    }
    return pattern + '%';
}

/// The literal kinds are ClipKind's stored values.
std::string_view FilterCondition(ClipFilter filter) noexcept
{
    switch (filter)
    {
    case ClipFilter::Text:
        return " AND c.kind = 1";
    case ClipFilter::Images:
        return " AND c.kind = 2";
    case ClipFilter::Files:
        return " AND c.kind = 3";
    case ClipFilter::Pinned:
        return " AND c.pinned = 1";
    case ClipFilter::All:
        break;
    }
    return {};
}

/// The SQL for a search plus its text parameters, in binding order (the row limit is bound last).
struct SearchStatement
{
    std::string sql;
    std::vector<std::string> parameters;
};

/// One MATCH for all indexed words (their phrases ANDed), one LIKE condition per short word.
SearchStatement BuildSearch(const SearchQuery& query)
{
    std::vector<std::string> indexedWords;
    std::vector<std::string> shortWords;
    for (const std::wstring& word : text::SplitWords(query.text))
    {
        auto& bucket = text::CodePointCount(word) >= kMinIndexedWord ? indexedWords : shortWords;
        bucket.push_back(text::ToUtf8(word));
    }

    SearchStatement search;
    search.sql = std::format("SELECT {} FROM clips c WHERE 1", kRecordColumns);
    if (!indexedWords.empty())
    {
        std::string match;
        for (const std::string& word : indexedWords)
        {
            match += (match.empty() ? "" : " AND ") + FtsPhrase(word);
        }
        search.sql += " AND c.id IN (SELECT rowid FROM clip_search WHERE clip_search MATCH ?)";
        search.parameters.push_back(std::move(match));
    }
    // The same columns the index covers (body, ocr, source = app name and window title).
    for (const std::string& word : shortWords)
    {
        search.sql += " AND (c.text LIKE ? ESCAPE '\\' OR c.ocr_text LIKE ? ESCAPE '\\'"
                      " OR c.source_name LIKE ? ESCAPE '\\' OR c.source_title LIKE ? ESCAPE '\\')";
        const std::string pattern = LikePattern(word);
        search.parameters.insert(search.parameters.end(), { pattern, pattern, pattern, pattern });
    }
    search.sql += FilterCondition(query.filter);
    search.sql += " ORDER BY c.last_used_at DESC, c.id DESC LIMIT ?;";
    return search;
}
}  // namespace

SqliteClipRepository::SqliteClipRepository(Database& database) noexcept : m_database(database)
{
}

AddResult SqliteClipRepository::Add(const NewClip& clip)
{
    const auto lock = m_database.Lock();
    Transaction transaction(m_database);
    const UnixMillis now = NextTimestamp();

    AddResult result;
    if (const auto existing = FindByHash(clip.contentHash))
    {
        m_database
            .Prepare("UPDATE clips SET last_used_at = ?, copy_count = copy_count + 1, source_exe = ?, "
                     "source_path = ?, source_name = ?, source_title = ? WHERE id = ?;")
            .Bind(1, now)
            .Bind(2, clip.source.exeName)
            .Bind(3, clip.source.exePath)
            .Bind(4, clip.source.appName)
            .Bind(5, clip.source.windowTitle)
            .Bind(6, *existing)
            .Run();
        result = { *existing, false };
    }
    else
    {
        m_database
            .Prepare("INSERT INTO clips(kind, text, preview, source_exe, source_path, source_name, source_title, "
                     "content_hash, size_bytes, width, height, created_at, last_used_at) "
                     "VALUES(?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?);")
            .Bind(1, static_cast<std::int64_t>(clip.kind))
            .Bind(2, clip.text)
            .Bind(3, clip.preview)
            .Bind(4, clip.source.exeName)
            .Bind(5, clip.source.exePath)
            .Bind(6, clip.source.appName)
            .Bind(7, clip.source.windowTitle)
            .BindBlob(8, clip.contentHash)
            .Bind(9, clip.sizeBytes)
            .Bind(10, std::int64_t{ clip.width })
            .Bind(11, std::int64_t{ clip.height })
            .Bind(12, now)
            .Bind(13, now)
            .Run();
        result = { m_database.LastInsertId(), true };
    }

    SavePayloads(result.id, clip.payloads);
    Reindex(result.id);
    transaction.Commit();
    return result;
}

std::vector<ClipRecord> SqliteClipRepository::Search(const SearchQuery& query)
{
    const SearchStatement search = BuildSearch(query);
    const auto lock = m_database.Lock();
    Statement statement = m_database.Prepare(search.sql);
    int index = 1;
    for (const std::string& parameter : search.parameters)
    {
        statement.Bind(index++, std::string_view(parameter));
    }
    statement.Bind(index, std::int64_t{ query.limit });

    std::vector<ClipRecord> records;
    while (statement.Step())
    {
        records.push_back(ReadRecord(statement));
    }
    return records;
}

std::optional<ClipRecord> SqliteClipRepository::Find(ClipId id)
{
    const auto lock = m_database.Lock();
    Statement statement = m_database.Prepare(std::format("SELECT {} FROM clips c WHERE c.id = ?;", kRecordColumns));
    statement.Bind(1, id);
    if (!statement.Step())
    {
        return std::nullopt;
    }
    return ReadRecord(statement);
}

std::wstring SqliteClipRepository::LoadText(ClipId id)
{
    const auto lock = m_database.Lock();
    Statement statement = m_database.Prepare("SELECT text FROM clips WHERE id = ?;");
    statement.Bind(1, id);
    return statement.Step() ? statement.Text(0) : std::wstring();
}

std::optional<Bytes> SqliteClipRepository::LoadPayload(ClipId id, std::string_view name)
{
    const auto lock = m_database.Lock();
    Statement statement = m_database.Prepare("SELECT data FROM clip_payloads WHERE clip_id = ? AND name = ?;");
    statement.Bind(1, id).Bind(2, name);
    if (!statement.Step())
    {
        return std::nullopt;
    }
    return statement.Blob(0);
}

void SqliteClipRepository::SetPinned(ClipId id, bool pinned)
{
    const auto lock = m_database.Lock();
    m_database.Prepare("UPDATE clips SET pinned = ? WHERE id = ?;").Bind(1, std::int64_t{ pinned }).Bind(2, id).Run();
}

void SqliteClipRepository::MarkUsed(ClipId id)
{
    const auto lock = m_database.Lock();
    m_database.Prepare("UPDATE clips SET last_used_at = ? WHERE id = ?;").Bind(1, NextTimestamp()).Bind(2, id).Run();
}

void SqliteClipRepository::Remove(ClipId id)
{
    const auto lock = m_database.Lock();
    m_database.Prepare("DELETE FROM clips WHERE id = ?;").Bind(1, id).Run();
}

std::int64_t SqliteClipRepository::RemoveUnpinned()
{
    const auto lock = m_database.Lock();
    m_database.Execute("DELETE FROM clips WHERE pinned = 0;");
    const std::int64_t removed = m_database.ChangedRows();
    CompactAfterDelete();
    return removed;
}

std::int64_t SqliteClipRepository::TrimToSize(std::int64_t maxBytes)
{
    const auto lock = m_database.Lock();
    if (StorageBytes() <= maxBytes)
    {
        return 0;
    }

    // size_bytes is an estimate (the search index adds to it), so delete in rounds and re-measure.
    const std::int64_t target = maxBytes - maxBytes / kTrimHeadroomDivisor;
    std::int64_t removed = 0;
    for (int round = 0; round < kMaxTrimRounds; ++round)
    {
        std::int64_t toFree = StorageBytes() - target;
        if (toFree <= 0)
        {
            break;
        }

        // Collect first, delete after: the candidate query is finished before any of its rows go away.
        std::vector<ClipId> oldest;
        {
            Statement candidates =
                m_database.Prepare("SELECT id, size_bytes FROM clips WHERE pinned = 0 ORDER BY last_used_at, id;");
            while (toFree > 0 && candidates.Step())
            {
                oldest.push_back(candidates.Int64(0));
                // At least 1 KB per clip (row and index overhead), so tiny clips still make progress.
                toFree -= std::max<std::int64_t>(candidates.Int64(1), 1024);
            }
        }
        if (oldest.empty())
        {
            break;  // only pinned clips are left
        }

        Transaction transaction(m_database);
        Statement remove = m_database.Prepare("DELETE FROM clips WHERE id = ?;");
        for (const ClipId id : oldest)
        {
            remove.Bind(1, id).Run();
            remove.Reset();
        }
        transaction.Commit();
        removed += static_cast<std::int64_t>(oldest.size());
        CompactAfterDelete();
    }
    return removed;
}

std::int64_t SqliteClipRepository::Count()
{
    const auto lock = m_database.Lock();
    Statement statement = m_database.Prepare("SELECT count(*) FROM clips;");
    return statement.Step() ? statement.Int64(0) : 0;
}

std::int64_t SqliteClipRepository::StorageBytes()
{
    const auto lock = m_database.Lock();
    const auto pragma = [this](std::string_view name) {
        Statement statement = m_database.Prepare(std::format("PRAGMA {};", name));
        return statement.Step() ? statement.Int64(0) : 0;
    };
    return (pragma("page_count") - pragma("freelist_count")) * pragma("page_size");
}

std::vector<ClipId> SqliteClipRepository::ImagesAwaitingTextRecognition(int limit)
{
    const auto lock = m_database.Lock();
    Statement statement =
        m_database.Prepare("SELECT id FROM clips WHERE kind = 2 AND ocr_done = 0 ORDER BY last_used_at DESC LIMIT ?;");
    statement.Bind(1, std::int64_t{ limit });
    std::vector<ClipId> ids;
    while (statement.Step())
    {
        ids.push_back(statement.Int64(0));
    }
    return ids;
}

void SqliteClipRepository::SetRecognizedText(ClipId id, std::wstring_view text)
{
    const auto lock = m_database.Lock();
    Transaction transaction(m_database);
    m_database.Prepare("UPDATE clips SET ocr_text = ?, ocr_done = 1 WHERE id = ?;").Bind(1, text).Bind(2, id).Run();
    if (m_database.ChangedRows() > 0)  // the clip may have been deleted while its picture was being read
    {
        Reindex(id);
    }
    transaction.Commit();
}

std::wstring SqliteClipRepository::LoadRecognizedText(ClipId id)
{
    const auto lock = m_database.Lock();
    Statement statement = m_database.Prepare("SELECT ocr_text FROM clips WHERE id = ?;");
    statement.Bind(1, id);
    return statement.Step() ? statement.Text(0) : std::wstring();
}

UnixMillis SqliteClipRepository::NextTimestamp()
{
    // Strictly after every existing clip, so "most recently used" is never a tie, even within one millisecond.
    Statement statement = m_database.Prepare("SELECT max(last_used_at) FROM clips;");
    const UnixMillis newest = statement.Step() ? statement.Int64(0) : 0;
    return std::max(NowUnixMillis(), newest + 1);
}

std::optional<ClipId> SqliteClipRepository::FindByHash(const Hash256& hash)
{
    Statement statement = m_database.Prepare("SELECT id FROM clips WHERE content_hash = ?;");
    statement.BindBlob(1, hash);
    if (!statement.Step())
    {
        return std::nullopt;
    }
    return statement.Int64(0);
}

void SqliteClipRepository::SavePayloads(ClipId id, const std::vector<ClipPayload>& payloads)
{
    Statement upsert = m_database.Prepare("INSERT INTO clip_payloads(clip_id, name, data) VALUES(?, ?, ?) "
                                          "ON CONFLICT(clip_id, name) DO UPDATE SET data = excluded.data;");
    for (const ClipPayload& payload : payloads)
    {
        upsert.Bind(1, id).Bind(2, std::string_view(payload.name)).BindBlob(3, payload.data).Run();
        upsert.Reset();
    }
}

void SqliteClipRepository::Reindex(ClipId id)
{
    Statement read =
        m_database.Prepare("SELECT text, ocr_text, source_name || ' ' || source_title FROM clips WHERE id = ?;");
    read.Bind(1, id);
    if (!read.Step())
    {
        return;
    }
    const std::wstring text = read.Text(0);
    const std::wstring body = text.substr(0, std::min(text.size(), kMaxIndexedChars));

    // A clip copied again is already indexed: drop its old entry before adding the current one.
    m_database.Prepare("DELETE FROM clip_search WHERE rowid = ?;").Bind(1, id).Run();
    m_database.Prepare("INSERT INTO clip_search(rowid, body, ocr, source) VALUES(?, ?, ?, ?);")
        .Bind(1, id)
        .Bind(2, body)
        .Bind(3, read.Text(1))
        .Bind(4, read.Text(2))
        .Run();
}

void SqliteClipRepository::CompactAfterDelete()
{
    // Deleted rows leave tombstones in the search index until its segments are merged.
    m_database.Execute("INSERT INTO clip_search(clip_search) VALUES('optimize');");
    // auto_vacuum = INCREMENTAL keeps free pages in the file until asked; this hands them back.
    m_database.Execute("PRAGMA incremental_vacuum;");
}
}  // namespace clippy::storage
