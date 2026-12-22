#include "ClippyCore/Domain/ContentDetection.h"

#include "ClippyCore/Foundation/Text.h"

#include <algorithm>
#include <array>
#include <cwctype>
#include <filesystem>
#include <format>

// The heuristics stay deliberately simple: a wrong guess only changes an icon or a font, never what gets pasted.

namespace clippy
{
namespace
{
/// The parts of a multi-file preview around the count: "report.pdf + 2 more".
constexpr std::wstring_view kMoreFilesSuffix = L" more";
constexpr std::wstring_view kMoreFilesJoint = L" + ";

/// The first half of a character outside the Basic Multilingual Plane (emoji, many CJK ideographs).
constexpr bool IsHighSurrogate(wchar_t ch) noexcept
{
    return ch >= 0xD800 && ch <= 0xDBFF;
}

std::optional<std::uint32_t> HexDigit(wchar_t ch) noexcept
{
    if (ch >= L'0' && ch <= L'9')
    {
        return static_cast<std::uint32_t>(ch - L'0');
    }
    if (ch >= L'a' && ch <= L'f')
    {
        return static_cast<std::uint32_t>(ch - L'a' + 10);
    }
    if (ch >= L'A' && ch <= L'F')
    {
        return static_cast<std::uint32_t>(ch - L'A' + 10);
    }
    return std::nullopt;
}
}  // namespace

std::wstring MakePreview(std::wstring_view text, std::size_t maxChars)
{
    // The whole text, not just its first line: "{" alone says nothing about a block of JSON, and a greeting
    // line says little about the mail that follows it.
    std::wstring preview;
    bool pendingSpace = false;
    for (const wchar_t ch : text)
    {
        if (std::iswspace(ch))
        {
            pendingSpace = !preview.empty();
            continue;
        }
        if (preview.size() >= maxChars)
        {
            if (!preview.empty() && IsHighSurrogate(preview.back()))
            {
                preview.pop_back();  // its second half didn't fit: drop the whole character
            }
            preview += L'…';
            break;
        }
        if (pendingSpace)
        {
            preview += L' ';
            pendingSpace = false;
        }
        preview += ch;
    }
    return preview;
}

std::wstring MakeFilesPreview(std::span<const std::wstring> paths)
{
    std::wstring first = std::filesystem::path(paths.front()).filename().wstring();
    if (first.empty())
    {
        first = paths.front();  // a drive root such as "C:\"
    }
    if (paths.size() == 1)
    {
        return first;
    }
    return std::format(L"{}{}{}{}", first, kMoreFilesJoint, paths.size() - 1, kMoreFilesSuffix);
}

bool IsMultiFilePreview(std::wstring_view preview)
{
    // The exact shape MakeFilesPreview() builds: a single file merely named "notes more.txt" doesn't match.
    if (!preview.ends_with(kMoreFilesSuffix))
    {
        return false;
    }
    const std::wstring_view counted = preview.substr(0, preview.size() - kMoreFilesSuffix.size());
    const std::size_t lastNonDigit = counted.find_last_not_of(L"0123456789");
    const std::size_t countStart = lastNonDigit == std::wstring_view::npos ? 0 : lastNonDigit + 1;
    return countStart < counted.size() && counted.substr(0, countStart).ends_with(kMoreFilesJoint);
}

bool LooksLikeUrl(std::wstring_view text)
{
    const std::wstring trimmed = text::Trim(text);
    if (trimmed.empty() || trimmed.find_first_of(L" \t\r\n") != std::wstring::npos)
    {
        return false;
    }
    static constexpr std::array<std::wstring_view, 6> kPrefixes = {
        L"http://", L"https://", L"ftp://", L"file:", L"www.", L"mailto:",
    };
    const std::wstring lower = text::ToLower(trimmed);
    return std::ranges::any_of(kPrefixes, [&](std::wstring_view prefix) { return lower.starts_with(prefix); });
}

std::optional<std::wstring> OpenableUrl(std::wstring_view text)
{
    if (!LooksLikeUrl(text))
    {
        return std::nullopt;
    }
    const std::wstring url = text::Trim(text);
    const std::wstring lower = text::ToLower(url);
    if (lower.starts_with(L"www."))
    {
        return L"https://" + url;
    }
    static constexpr std::array<std::wstring_view, 4> kOpenable = { L"http://", L"https://", L"ftp://", L"mailto:" };
    if (std::ranges::any_of(kOpenable, [&](std::wstring_view prefix) { return lower.starts_with(prefix); }))
    {
        return url;
    }
    return std::nullopt;
}

std::optional<std::uint32_t> TryParseHexColor(std::wstring_view text)
{
    const std::wstring trimmed = text::Trim(text);
    if (trimmed.size() < 2 || trimmed.front() != L'#')
    {
        return std::nullopt;
    }
    const std::wstring_view hex = std::wstring_view(trimmed).substr(1);
    if (hex.size() != 3 && hex.size() != 6 && hex.size() != 8)
    {
        return std::nullopt;
    }

    std::array<std::uint32_t, 8> digits{};
    for (std::size_t i = 0; i < hex.size(); ++i)
    {
        const auto digit = HexDigit(hex[i]);
        if (!digit)
        {
            return std::nullopt;
        }
        digits[i] = *digit;
    }

    // "#abc" means "#aabbcc", and a doubled hex digit is the digit times 17 (0xA * 17 == 0xAA).
    const auto pair = [&](std::size_t i) { return digits[i] * 16 + digits[i + 1]; };
    const bool shortForm = hex.size() == 3;
    const std::uint32_t red = shortForm ? digits[0] * 17 : pair(0);
    const std::uint32_t green = shortForm ? digits[1] * 17 : pair(2);
    const std::uint32_t blue = shortForm ? digits[2] * 17 : pair(4);
    const std::uint32_t alpha = hex.size() == 8 ? pair(6) : 0xFF;
    return (alpha << 24) | (red << 16) | (green << 8) | blue;
}

bool LooksLikeCode(std::wstring_view text)
{
    if (text.find(L'\n') == std::wstring_view::npos)
    {
        return false;
    }
    static constexpr std::array<std::wstring_view, 12> kMarkers = {
        L"{", L"};", L"=>", L"</", L"#include", L"def ", L"fn ", L"const ", L"import ", L"SELECT ", L"\n    ", L"\n\t",
    };
    const auto hits = std::ranges::count_if(
        kMarkers, [&](std::wstring_view marker) { return text.find(marker) != std::wstring_view::npos; });
    // Two different markers: prose sometimes has one (an indented line, a brace), code nearly always several.
    return hits >= 2;
}
}  // namespace clippy
