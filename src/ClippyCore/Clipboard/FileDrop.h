#pragma once

#include "ClippyCore/Foundation/Bytes.h"

#include <span>
#include <string>
#include <vector>

// CF_HDROP is the file list Explorer puts on the clipboard: a DROPFILES header followed by NUL-separated paths,
// ending with an extra NUL.

namespace clippy::clipboard
{
/// The paths in a CF_HDROP payload, wide or legacy ANSI. Malformed input yields no paths, or those before the
/// damage; it is never an error.
[[nodiscard]] std::vector<std::wstring> ParseFileDrop(std::span<const std::uint8_t> dropFiles);

/// A wide CF_HDROP payload listing these paths. Paths must be non-empty: an empty one would end the list early.
[[nodiscard]] Bytes BuildFileDrop(std::span<const std::wstring> paths);
}  // namespace clippy::clipboard
