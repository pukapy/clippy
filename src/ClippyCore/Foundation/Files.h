#pragma once

#include "ClippyCore/Foundation/Bytes.h"

#include <filesystem>
#include <span>
#include <string_view>

namespace clippy::files
{
/// The whole file. Throws clippy::Error when it cannot be opened.
[[nodiscard]] Bytes ReadAll(const std::filesystem::path& file);

/// Writes "<file>.tmp", flushes it to disk and renames it over the target: readers, a crash or a power cut leave
/// either the old file or the complete new one, never a half-written file. Meant for small files (the key
/// file); throws clippy::Error on failure.
void WriteAtomically(const std::filesystem::path& file, std::span<const std::uint8_t> data);

/// Renames "<file>" to "<file>.<suffix>" if it exists. An existing target is replaced, so pass a unique suffix
/// (e.g. one with a timestamp). Never throws; returns whether something was moved.
bool MoveAside(const std::filesystem::path& file, std::wstring_view suffix) noexcept;
}  // namespace clippy::files
