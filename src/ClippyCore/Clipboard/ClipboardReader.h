#pragma once

#include "ClippyCore/Clipboard/ClipboardSnapshot.h"

#include <cstddef>

namespace clippy::clipboard
{
/// Size caps per format, in bytes. A larger payload is skipped rather than copied, so one enormous copy can
/// neither stall the UI thread nor bloat the history.
struct ReadLimits
{
    /// CF_UNICODETEXT: about 8M characters.
    std::size_t maxTextBytes = std::size_t{ 16 } << 20;

    /// HTML Format and RTF, each.
    std::size_t maxRichTextBytes = std::size_t{ 16 } << 20;

    /// PNG or DIB.
    std::size_t maxImageBytes = std::size_t{ 64 } << 20;

    /// CF_HDROP.
    std::size_t maxFileListBytes = std::size_t{ 4 } << 20;
};

/// What a visit to the clipboard found.
enum class ReadOutcome
{
    /// The snapshot holds something worth keeping.
    Captured,

    /// Another app holds the clipboard; try again shortly.
    Busy,

    /// Marked private (password managers, "don't keep in history").
    Private,

    /// Nothing Clippy keeps (only app-specific formats).
    Unsupported,
};

/// The outcome and, when it is Captured, the content. For any other outcome the snapshot holds at most the
/// sequence number and the source.
struct ReadResult
{
    ReadOutcome outcome = ReadOutcome::Unsupported;
    ClipboardSnapshot snapshot;
};

/// Reads the Windows clipboard into a ClipboardSnapshot. It records facts only; deciding what to keep is the capture
/// pipeline's job.
///
/// Each visit is as brief as possible, because no other app can use the clipboard meanwhile: it copies only the
/// formats Clippy keeps and closes the clipboard again. Priority: files, then text (rich formats alongside), then an
/// image. Text wins over the picture of the selection that Excel and Word add, except a lone URL next to an image (a
/// browser's "Copy image").
class ClipboardReader
{
public:
    explicit ClipboardReader(ReadLimits limits = {}) noexcept;

    /// Opens the clipboard for owner (Clippy's message window), copies what Clippy keeps and closes it again.
    /// Call it right after a clipboard change: the source app is identified from the current clipboard owner and
    /// foreground window. Busy means another app holds the clipboard; retry shortly. Missing, empty or oversized
    /// formats are skipped, never reported as errors.
    [[nodiscard]] ReadResult Read(HWND owner) const;

private:
    ReadLimits m_limits;
};
}  // namespace clippy::clipboard
