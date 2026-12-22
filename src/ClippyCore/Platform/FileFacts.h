#pragma once

#include "ClippyCore/Platform/AppIcon.h"

#include <cstdint>
#include <string>

namespace clippy::platform
{
/// What the file system says about one copied path when it was looked up: whether it is still there, how big it is
/// and which icon it has.
struct FileFacts
{
    bool exists = false;
    bool isFolder = false;

    /// Set for files only.
    std::int64_t sizeBytes = 0;

    /// 48x48 pixels: the item's own icon, or its type's icon when the item no longer exists.
    UniqueIcon icon;
};

/// Looks the path up. This can block for seconds on a slow or offline network share, so call it off the UI
/// thread, on a thread with COM initialized (the shell's icon lists need it).
[[nodiscard]] FileFacts InspectFile(const std::wstring& path);
}  // namespace clippy::platform
