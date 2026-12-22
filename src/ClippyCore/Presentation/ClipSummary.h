#pragma once

#include "ClippyCore/Domain/Clip.h"

#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>

namespace clippy::presentation
{
/// One row of the result list.
struct ClipSummary
{
    /// The preview line, a file name, a picture's text, or "Image".
    std::wstring title;

    /// For example "Link  ·  Google Chrome  ·  4m".
    std::wstring subtitle;

    /// Shown until an app icon or thumbnail is available.
    std::wstring glyph;

    /// The color as 0xAARRGGBB, for color clips.
    std::optional<std::uint32_t> swatch;

    /// True when the whole text is one URL.
    bool isLink = false;
};

/// Describes clip for its list row. now is passed in, not read, so the relative age is testable.
[[nodiscard]] ClipSummary Summarize(const ClipRecord& clip, UnixMillis now);

// Lines of the details panel.

/// The app and window a clip came from: "Google Chrome  —  Inbox".
[[nodiscard]] std::wstring DescribeSource(const ClipSource& source);

/// How often the content was copied: "Once", "1,234 times".
[[nodiscard]] std::wstring DescribeCopies(int copyCount);

/// Characters and lines: "7 characters  ·  2 lines", prefixed with "Link" for a link.
[[nodiscard]] std::wstring DescribeText(std::wstring_view text, bool isLink);

/// Dimensions and size: "1920 × 1080 pixels  ·  2.1 MB".
[[nodiscard]] std::wstring DescribeImage(const ClipRecord& clip);

/// "RGB 139, 92, 246".
[[nodiscard]] std::wstring DescribeColor(std::uint32_t argb);

/// "3 files", then what looking them up found: "3 files  ·  4.2 MB", "3 files  ·  1 missing". bytes is the
/// size of the files still there; folders count as files of no size.
[[nodiscard]] std::wstring DescribeFiles(std::size_t count, std::optional<std::int64_t> bytes = std::nullopt,
                                         std::size_t missing = 0);

/// How the preview pane sets a text clip.
enum class TextStyle
{
    /// Regular paragraphs.
    Body,

    /// One short line, shown large.
    Headline,

    /// Monospaced.
    Code,
};

/// Code when the text looks like code, Headline for a single line of up to 140 characters, otherwise Body.
[[nodiscard]] TextStyle ChooseTextStyle(std::wstring_view text);
}  // namespace clippy::presentation
