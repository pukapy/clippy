#include "ClippyCore/Foundation/Text.h"

#include <windows.h>

#include <algorithm>
#include <cwctype>

namespace clippy::text
{
// Here and in ToUtf16, invalid input becomes U+FFFD rather than an error: clipboard text from other apps is not
// guaranteed to be well-formed.
std::string ToUtf8(std::wstring_view text)
{
    if (text.empty())
    {
        return {};
    }
    const int sourceLength = static_cast<int>(text.size());
    const int size = WideCharToMultiByte(CP_UTF8, 0, text.data(), sourceLength, nullptr, 0, nullptr, nullptr);
    std::string utf8(static_cast<std::size_t>(size), '\0');
    WideCharToMultiByte(CP_UTF8, 0, text.data(), sourceLength, utf8.data(), size, nullptr, nullptr);
    return utf8;
}

std::wstring ToUtf16(std::string_view utf8)
{
    if (utf8.empty())
    {
        return {};
    }
    const int sourceLength = static_cast<int>(utf8.size());
    const int size = MultiByteToWideChar(CP_UTF8, 0, utf8.data(), sourceLength, nullptr, 0);
    std::wstring text(static_cast<std::size_t>(size), L'\0');
    MultiByteToWideChar(CP_UTF8, 0, utf8.data(), sourceLength, text.data(), size);
    return text;
}

std::wstring ToLower(std::wstring_view text)
{
    std::wstring lower(text);
    if (!lower.empty())
    {
        CharLowerBuffW(lower.data(), static_cast<DWORD>(lower.size()));
    }
    return lower;
}

std::wstring Trim(std::wstring_view text)
{
    const auto isSpace = [](wchar_t ch) { return std::iswspace(ch) != 0; };
    const auto first = std::find_if_not(text.begin(), text.end(), isSpace);
    const auto last = std::find_if_not(text.rbegin(), text.rend(), isSpace).base();
    return first < last ? std::wstring(first, last) : std::wstring();
}

bool IsBlank(std::wstring_view text) noexcept
{
    return std::all_of(text.begin(), text.end(), [](wchar_t ch) { return std::iswspace(ch) != 0; });
}

std::vector<std::wstring> SplitLines(std::wstring_view text)
{
    std::vector<std::wstring> lines;
    std::size_t start = 0;
    while (start <= text.size())
    {
        const std::size_t end = std::min(text.find(L'\n', start), text.size());
        std::wstring_view line = text.substr(start, end - start);
        if (line.ends_with(L'\r'))
        {
            line.remove_suffix(1);
        }
        if (!line.empty())
        {
            lines.emplace_back(line);
        }
        start = end + 1;
    }
    return lines;
}

std::vector<std::wstring> SplitWords(std::wstring_view text)
{
    std::vector<std::wstring> words;
    std::size_t position = 0;
    while (position < text.size())
    {
        while (position < text.size() && std::iswspace(text[position]))
        {
            ++position;
        }
        const std::size_t start = position;
        while (position < text.size() && !std::iswspace(text[position]))
        {
            ++position;
        }
        if (position > start)
        {
            words.emplace_back(text.substr(start, position - start));
        }
    }
    return words;
}

std::wstring Join(std::span<const std::wstring> parts, std::wstring_view separator)
{
    std::wstring joined;
    for (std::size_t i = 0; i < parts.size(); ++i)
    {
        if (i != 0)
        {
            joined += separator;
        }
        joined += parts[i];
    }
    return joined;
}

std::size_t CodePointCount(std::wstring_view text) noexcept
{
    // Every code point has exactly one UTF-16 unit that is not a low surrogate.
    return static_cast<std::size_t>(
        std::count_if(text.begin(), text.end(), [](wchar_t ch) { return !IS_LOW_SURROGATE(ch); }));
}
}  // namespace clippy::text
