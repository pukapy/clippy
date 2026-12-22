#pragma once

#include <windows.h>

namespace clippy::platform
{
/// Whether Clippy may paste into window: a visible window of another app that the user works in, as opposed to the
/// taskbar, tray overflow, task switcher or Clippy itself.
[[nodiscard]] bool IsPasteTarget(HWND window);
}  // namespace clippy::platform
