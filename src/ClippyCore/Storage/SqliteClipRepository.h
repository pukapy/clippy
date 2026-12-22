#pragma once

#include "ClippyCore/Domain/IClipRepository.h"

namespace clippy::storage
{
class Database;

/// IClipRepository on one connection to the encrypted history, which must outlive this object and have its schema
/// migrated.
///
/// Every call holds the connection's lock, so one repository can serve several threads; writes from different
/// connections are serialized by SQLite (write transactions and the busy timeout).
///
/// Search uses a contentless FTS5 trigram index, which stores no text of its own: a word of three or more characters
/// matches any substring of the first 256K characters of a text, case- and accent-insensitively. Shorter words fall
/// back to a LIKE scan, which folds ASCII letters only. Text found in pictures lives in ocr_text and is indexed like
/// the clip's own text.
///
/// Large payloads (images, HTML) live in their own table, so listing and searching never read megabytes of data.
class SqliteClipRepository final : public IClipRepository
{
public:
    explicit SqliteClipRepository(Database& database) noexcept;

    AddResult Add(const NewClip& clip) override;
    std::vector<ClipRecord> Search(const SearchQuery& query) override;
    std::optional<ClipRecord> Find(ClipId id) override;
    std::wstring LoadText(ClipId id) override;
    std::optional<Bytes> LoadPayload(ClipId id, std::string_view name) override;
    void SetPinned(ClipId id, bool pinned) override;
    void MarkUsed(ClipId id) override;
    void Remove(ClipId id) override;
    std::int64_t RemoveUnpinned() override;
    std::int64_t TrimToSize(std::int64_t maxBytes) override;
    std::int64_t Count() override;
    std::int64_t StorageBytes() override;
    std::vector<ClipId> ImagesAwaitingTextRecognition(int limit) override;
    void SetRecognizedText(ClipId id, std::wstring_view text) override;
    std::wstring LoadRecognizedText(ClipId id) override;

private:
    // The helpers below expect the caller to hold the connection's lock.

    /// A recency timestamp later than every stored one, so "most recently used" never ties.
    [[nodiscard]] UnixMillis NextTimestamp();

    [[nodiscard]] std::optional<ClipId> FindByHash(const Hash256& hash);

    /// Inserts the payloads, replacing stored ones of the same name; other stored payloads are kept.
    void SavePayloads(ClipId id, const std::vector<ClipPayload>& payloads);

    /// Rewrites the clip's search-index entry from its stored text and source.
    void Reindex(ClipId id);

    /// After deletions: merges the search index and returns free pages to the file system.
    void CompactAfterDelete();

    Database& m_database;
};
}  // namespace clippy::storage
