#pragma once

#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <string_view>

// Pure rules that look at clip text. No I/O and no state, so they are trivially unit-tested (PresentationTests.cpp).

namespace clippy
{
/// The text as one line for lists: every run of whitespace (line breaks too) becomes one space, and the result is
/// cut at maxChars (UTF-16 units) with an ellipsis. The cut never splits a character made of two UTF-16 units.
[[nodiscard]] std::wstring MakePreview(std::wstring_view text, std::size_t maxChars = 240);

/// The list preview of a file clip: the first file's name, then "+ N more" when there are others ("report.pdf
/// + 2 more"). paths must not be empty.
[[nodiscard]] std::wstring MakeFilesPreview(std::span<const std::wstring> paths);

/// Whether a MakeFilesPreview() preview stands for more than one file.
[[nodiscard]] bool IsMultiFilePreview(std::wstring_view preview);

/// A single address and nothing else: http, https, ftp, file, www. or mailto.
[[nodiscard]] bool LooksLikeUrl(std::wstring_view text);

/// What to open for a link clip: the trimmed address, with "https://" added to a bare "www." one. nullopt for
/// anything but web and mail addresses; file: links aren't opened, since they could just as well start a program.
[[nodiscard]] std::optional<std::wstring> OpenableUrl(std::wstring_view text);

/// "#rgb", "#rrggbb" or "#rrggbbaa" (CSS order) as 0xAARRGGBB.
[[nodiscard]] std::optional<std::uint32_t> TryParseHexColor(std::wstring_view text);

/// Multi-line text with at least two typical code markers (braces, arrows, tags, indentation...).
[[nodiscard]] bool LooksLikeCode(std::wstring_view text);
}  // namespace clippy
