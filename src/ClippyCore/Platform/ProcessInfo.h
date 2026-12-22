#pragma once

#include <windows.h>

#include <filesystem>
#include <string>

namespace clippy::platform
{
/// Full path of a process's executable, or empty when it cannot be queried (e.g. elevated processes).
[[nodiscard]] std::wstring QueryProcessImagePath(DWORD processId);

/// The "File description" from an executable's version resource ("Google Chrome"), or empty.
[[nodiscard]] std::wstring QueryFileDescription(const std::filesystem::path& executable);
}  // namespace clippy::platform
