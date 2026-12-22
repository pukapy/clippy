#pragma once

#include "ClippyCore/Foundation/Bytes.h"
#include "ClippyCore/Foundation/Time.h"

#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

// The clipboard-history domain model: plain data with no behavior and no dependencies beyond Foundation, so every
// layer can use these types.

namespace clippy
{
/// Identifies a stored clip: its row id, positive once stored.
using ClipId = std::int64_t;

/// What a clip holds. Exactly one kind per clip: copying cells in Excel yields Text, not a picture.
/// The values are stored in the database: never renumber them.
enum class ClipKind : int
{
    Text = 1,
    Image = 2,
    Files = 3,
};

/// Names of the payloads stored next to a clip (besides its plain text). They are stored in the database: never
/// rename them.
namespace payloads
{
/// "HTML Format", for pasting with formatting.
inline constexpr std::string_view kHtml = "html";

/// "Rich Text Format".
inline constexpr std::string_view kRtf = "rtf";

/// The full image, as PNG.
inline constexpr std::string_view kPng = "png";

/// A small PNG for the result list.
inline constexpr std::string_view kThumbnail = "thumbnail";

/// CF_HDROP (DROPFILES), for pasting files.
inline constexpr std::string_view kFileDrop = "file-drop";

/// "Preferred DropEffect" of copied files as a 4-byte DWORD: DROPEFFECT_MOVE (2) when they were cut. Only
/// the files' locations are ever stored, never their content.
inline constexpr std::string_view kFileDropEffect = "file-drop-effect";
}  // namespace payloads

/// The DROPEFFECT_MOVE bit of kFileDropEffect: the files were cut, so they may have moved since.
inline constexpr std::uint32_t kDropEffectMove = 2;

/// One named blob stored next to a clip; name is one of payloads::k*.
struct ClipPayload
{
    std::string name;
    Bytes data;
};

/// The app a clip was copied from. Any field may be empty when Windows does not tell.
struct ClipSource
{
    /// Executable name, e.g. "chrome.exe".
    std::wstring exeName;

    /// Full path of the executable, used to show the app's icon.
    std::wstring exePath;

    /// Display name, e.g. "Google Chrome".
    std::wstring appName;

    /// Title of the foreground window when the clip was copied.
    std::wstring windowTitle;
};

/// A clip about to be stored.
struct NewClip
{
    ClipKind kind = ClipKind::Text;

    /// Plain text, or newline-separated paths for Files; empty for images.
    std::wstring text;

    /// One short line for lists: the text on one line, the file names or the image size.
    std::wstring preview;

    ClipSource source;

    /// Equal content, equal hash: copying the same content again bumps the existing clip.
    Hash256 contentHash{};

    /// UTF-16 text plus all payloads: roughly what deleting the clip frees.
    std::int64_t sizeBytes = 0;

    /// Width in pixels; images only.
    int width = 0;

    /// Height in pixels; images only.
    int height = 0;

    std::vector<ClipPayload> payloads;
};

/// A stored clip as lists and searches return it: everything but the content, which is loaded separately
/// (IClipRepository::LoadText and LoadPayload).
struct ClipRecord
{
    ClipId id = 0;
    ClipKind kind = ClipKind::Text;

    /// As in NewClip.
    std::wstring preview;

    /// Where it was copied from most recently.
    ClipSource source;

    /// As in NewClip.
    std::int64_t sizeBytes = 0;

    /// Size of the text alone (UTF-8); tells a short clip from a long one cheaply.
    std::int64_t textBytes = 0;

    /// Images only: the beginning of the text found in the picture (OCR), empty when none was found (yet).
    std::wstring recognizedText;

    /// Width in pixels; images only.
    int width = 0;

    /// Height in pixels; images only.
    int height = 0;

    /// When the content was first copied.
    UnixMillis createdAt = 0;

    /// When it was last copied or pasted from the history. Lists are in this order, most recent first.
    UnixMillis lastUsedAt = 0;

    /// How often this content was copied; 1 for a new clip.
    int copyCount = 0;

    /// Kept when the history is cleared or trimmed.
    bool pinned = false;
};

/// What IClipRepository::Add did.
struct AddResult
{
    /// The new clip, or the identical one that was moved to the top.
    ClipId id = 0;

    /// False when an identical clip existed and was moved to the top instead.
    bool inserted = false;
};

/// Which clips a search returns.
enum class ClipFilter : int
{
    All,
    Text,
    Images,
    Files,
    Pinned,
};

/// What to look for; see IClipRepository::Search.
struct SearchQuery
{
    /// Words that must all match; blank text matches every clip.
    std::wstring text;

    ClipFilter filter = ClipFilter::All;

    /// The most results to return, most recently used first.
    int limit = 400;
};
}  // namespace clippy
