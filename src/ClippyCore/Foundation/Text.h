#pragma once

#include <span>
#include <string>
#include <string_view>
#include <vector>

// Clippy works in UTF-16 (std::wstring, the native encoding of Windows APIs) and stores UTF-8 (SQLite TEXT).
// Conversions happen only at those boundaries.

namespace clippy::text
{
/// UTF-16 to UTF-8 and back. Malformed input never throws: invalid sequences become U+FFFD.
[[nodiscard]] std::string ToUtf8(std::wstring_view text);
[[nodiscard]] std::wstring ToUtf16(std::string_view utf8);

/// Lower-cases with Windows' casing rules (CharLowerBuff), so non-ASCII letters work too. Used to make keys such
/// as executable names and paths case-insensitive.
[[nodiscard]] std::wstring ToLower(std::wstring_view text);

/// Whitespace is what std::iswspace classifies as such. IsBlank is also true for empty text.
[[nodiscard]] std::wstring Trim(std::wstring_view text);
[[nodiscard]] bool IsBlank(std::wstring_view text) noexcept;

/// Lines separated by "\n" (a trailing "\r" is dropped); empty lines are skipped.
[[nodiscard]] std::vector<std::wstring> SplitLines(std::wstring_view text);

/// Words separated by whitespace.
[[nodiscard]] std::vector<std::wstring> SplitWords(std::wstring_view text);

/// The parts with separator between neighbors: Join({ L"a", L"b" }, L", ") is L"a, b".
[[nodiscard]] std::wstring Join(std::span<const std::wstring> parts, std::wstring_view separator);

/// Number of Unicode code points (surrogate pairs count once).
[[nodiscard]] std::size_t CodePointCount(std::wstring_view text) noexcept;
}  // namespace clippy::text
