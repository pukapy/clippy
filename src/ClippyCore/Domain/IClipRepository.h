#pragma once

#include "ClippyCore/Domain/Clip.h"

#include <optional>

namespace clippy
{
/// The persistent clipboard history. Implementations are safe to call from several threads.
///
/// The capture pipeline, the paste use case and the popup depend on this interface, not on SQLite;
/// Storage/SqliteClipRepository implements it.
///
/// Recency orders everything: a clip moves to the top when it is copied again or pasted from the history.
/// Unknown ids are not an error: lookups find nothing and changes change nothing. Storage failures throw
/// clippy::Error.
class IClipRepository
{
public:
    virtual ~IClipRepository() = default;

    /// Stores a new clip. When a clip with the same content hash exists, that one moves to the top instead: its
    /// copy count grows, its source becomes this copy's, its payloads are refreshed, and it keeps its id,
    /// creation time and pin. All or nothing.
    virtual AddResult Add(const NewClip& clip) = 0;

    /// Clips that pass query.filter and match query.text, most recently used first, at most query.limit. Every
    /// word of the text must occur, case-insensitively, in the clip's text, in the text found in its picture or
    /// in where it came from (app name, window title); blank text matches every clip.
    [[nodiscard]] virtual std::vector<ClipRecord> Search(const SearchQuery& query) = 0;

    /// The clip's record, or nullopt when there is no such clip.
    [[nodiscard]] virtual std::optional<ClipRecord> Find(ClipId id) = 0;

    /// The full plain text: newline-separated paths for files, empty for images and unknown ids.
    [[nodiscard]] virtual std::wstring LoadText(ClipId id) = 0;

    /// One stored payload (see payloads::k*), or nullopt when the clip has none of that name.
    [[nodiscard]] virtual std::optional<Bytes> LoadPayload(ClipId id, std::string_view name) = 0;

    /// Pinned clips survive RemoveUnpinned() and TrimToSize(); only Remove() deletes them.
    virtual void SetPinned(ClipId id, bool pinned) = 0;

    /// Moves the clip to the top, e.g. after it was pasted. Does not count as a copy.
    virtual void MarkUsed(ClipId id) = 0;

    /// Deletes the clip with everything stored for it, pinned or not.
    virtual void Remove(ClipId id) = 0;

    /// Deletes every clip that is not pinned ("Clear history"). Returns how many were removed.
    virtual std::int64_t RemoveUnpinned() = 0;

    /// When StorageBytes() exceeds maxBytes, deletes the least recently used unpinned clips until the history is
    /// back under the limit with some headroom, so the next clip does not trigger another trim. Returns how many
    /// were removed. Pinned clips are never removed, so pinned content alone can keep the history over the limit.
    virtual std::int64_t TrimToSize(std::int64_t maxBytes) = 0;

    /// Number of stored clips, pinned ones included.
    [[nodiscard]] virtual std::int64_t Count() = 0;

    /// Bytes the history occupies on disk: clips, payloads and the search index together.
    [[nodiscard]] virtual std::int64_t StorageBytes() = 0;

    // Text in pictures

    /// Image clips not yet searched for text (OCR), most recently used first, at most limit.
    [[nodiscard]] virtual std::vector<ClipId> ImagesAwaitingTextRecognition(int limit) = 0;

    /// Stores the text found in an image clip (empty: none was found), makes it searchable and takes the clip
    /// off the waiting list.
    virtual void SetRecognizedText(ClipId id, std::wstring_view text) = 0;

    /// All the text found in an image clip; empty when none was found or recognition hasn't run yet.
    [[nodiscard]] virtual std::wstring LoadRecognizedText(ClipId id) = 0;
};
}  // namespace clippy
