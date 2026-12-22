#pragma once

#include "ClippyCore/Domain/Clip.h"

namespace clippy::platform
{
/// Which app put the current content on the clipboard: the clipboard owner's executable (falling back to the
/// foreground app) and the foreground window title.
///
/// Call it while the clipboard is open, right after a change. appName is left for the capture pipeline.
[[nodiscard]] ClipSource DescribeClipboardOwner();
}  // namespace clippy::platform
