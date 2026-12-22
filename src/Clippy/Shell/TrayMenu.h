#pragma once

#include <windows.h>

#include <string>

namespace clippy::shell
{
/// An entry of the tray menu. The values double as menu item ids, so None (0) is what a dismissed menu returns.
enum class TrayCommand
{
    None,
    Open,
    TogglePause,
    ToggleLaunchAtSignIn,
    Settings,
    ClearHistory,
    Support,
    Quit,
};

/// What the menu shows besides its fixed entries.
struct TrayMenuState
{
    bool recordingPaused = false;
    bool launchesAtSignIn = false;

    /// Shown next to "Open Clippy", e.g. "Win+Alt+V"; empty for none.
    std::wstring shortcut;
};

/// Shows the tray icon's context menu at the given screen point and blocks until it closes. Acting on the chosen
/// command is the caller's job.
/// @returns What the user picked, or TrayCommand::None when the menu was dismissed.
[[nodiscard]] TrayCommand ShowTrayMenu(HWND owner, POINT at, const TrayMenuState& state);
}  // namespace clippy::shell
