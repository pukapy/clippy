#include "ClippyCore/Presentation/ClipSummary.h"

#include "ClippyCore/Domain/ContentDetection.h"
#include "ClippyCore/Foundation/Text.h"
#include "ClippyCore/Presentation/Formatting.h"
#include "ClippyCore/Presentation/Glyphs.h"

#include <algorithm>
#include <filesystem>
#include <format>

namespace clippy::presentation
{
namespace
{
/// A middle dot (U+00B7) with two spaces either side.
constexpr std::wstring_view kSeparator = L"  ·  ";

/// "#rrggbbaa" (9 bytes) plus surrounding whitespace.
constexpr std::int64_t kMaxColorTextBytes = 16;

constexpr std::size_t kMaxHeadlineChars = 140;
constexpr std::size_t kMaxPictureTitleChars = 120;

std::wstring AppLabel(const ClipSource& source)
{
    if (!source.appName.empty())
    {
        return source.appName;
    }
    return std::filesystem::path(source.exeName).stem().wstring();
}
}  // namespace

// Color detection is limited to very short texts; a long text whose first line happens to be "#abc" is still text.
// It looks at the text alone: a color copied from a browser also carries HTML, which doesn't make it less a color.
ClipSummary Summarize(const ClipRecord& clip, UnixMillis now)
{
    ClipSummary summary;
    summary.title = clip.preview;
    std::wstring kind;

    switch (clip.kind)
    {
    case ClipKind::Text:
        if (clip.textBytes <= kMaxColorTextBytes)
        {
            summary.swatch = TryParseHexColor(clip.preview);
        }
        summary.isLink = !summary.swatch && LooksLikeUrl(clip.preview);
        kind = summary.swatch ? L"Color" : (summary.isLink ? L"Link" : L"Text");
        summary.glyph = summary.isLink ? glyphs::kLink : glyphs::kDocument;
        if (summary.title.empty())
        {
            summary.title = L"(whitespace)";
        }
        break;
    case ClipKind::Image:
    {
        // A screenshot reads better by what it says than as "Image".
        std::wstring text = MakePreview(clip.recognizedText, kMaxPictureTitleChars);
        summary.title = text.empty() ? std::wstring(L"Image") : std::move(text);
        kind = std::format(L"{} × {}", clip.width, clip.height);
        summary.glyph = glyphs::kPicture;
        break;
    }
    case ClipKind::Files:
    {
        const bool several = IsMultiFilePreview(clip.preview);
        kind = several ? L"Files" : L"File";
        summary.glyph = several ? glyphs::kFolder : glyphs::kPage;
        break;
    }
    }

    summary.subtitle = kind;
    if (const std::wstring app = AppLabel(clip.source); !app.empty())
    {
        summary.subtitle += kSeparator;
        summary.subtitle += app;
    }
    summary.subtitle += kSeparator;
    summary.subtitle += FormatRelativeTime(clip.lastUsedAt, now);
    return summary;
}

std::wstring DescribeSource(const ClipSource& source)
{
    std::wstring description = AppLabel(source);
    if (description.empty())
    {
        description = L"Unknown app";
    }
    if (!source.windowTitle.empty() && source.windowTitle != description)
    {
        description += L"  —  " + source.windowTitle;
    }
    return description;
}

std::wstring DescribeCopies(int copyCount)
{
    return copyCount <= 1 ? std::wstring(L"Once") : FormatCount(copyCount) + L" times";
}

std::wstring DescribeText(std::wstring_view text, bool isLink)
{
    const auto lines = 1 + std::ranges::count(text, L'\n');
    const std::size_t characters = text::CodePointCount(text);  // an emoji is one character, not two UTF-16 units
    std::wstring description = std::format(L"{} {}", FormatCount(static_cast<std::int64_t>(characters)),
                                           characters == 1 ? L"character" : L"characters");
    if (lines > 1)
    {
        description += std::format(L"{}{} lines", kSeparator, FormatCount(lines));
    }
    return isLink ? std::format(L"Link{}{}", kSeparator, description) : description;
}

std::wstring DescribeImage(const ClipRecord& clip)
{
    return std::format(L"{} × {} pixels{}{}", clip.width, clip.height, kSeparator, FormatByteSize(clip.sizeBytes));
}

std::wstring DescribeColor(std::uint32_t argb)
{
    const std::uint32_t alpha = argb >> 24;
    const std::wstring rgb = std::format(L"{}, {}, {}", (argb >> 16) & 0xFF, (argb >> 8) & 0xFF, argb & 0xFF);
    if (alpha == 0xFF)
    {
        return L"RGB " + rgb;
    }
    return std::format(L"RGBA {}, {}%", rgb, (alpha * 100 + 127) / 255);
}

std::wstring DescribeFiles(std::size_t count, std::optional<std::int64_t> bytes, std::size_t missing)
{
    std::wstring description =
        count == 1 ? std::wstring(L"1 file") : FormatCount(static_cast<std::int64_t>(count)) + L" files";
    if (missing == count && count > 0)
    {
        return description + std::format(L"{}{}", kSeparator, count == 1 ? L"missing" : L"all missing");
    }
    if (bytes && *bytes > 0)
    {
        description += std::format(L"{}{}", kSeparator, FormatByteSize(*bytes));
    }
    if (missing > 0)
    {
        description += std::format(L"{}{} missing", kSeparator, FormatCount(static_cast<std::int64_t>(missing)));
    }
    return description;
}

TextStyle ChooseTextStyle(std::wstring_view text)
{
    if (LooksLikeCode(text))
    {
        return TextStyle::Code;
    }
    const bool singleLine = text.find(L'\n') == std::wstring_view::npos;
    return singleLine && text.size() <= kMaxHeadlineChars ? TextStyle::Headline : TextStyle::Body;
}
}  // namespace clippy::presentation
