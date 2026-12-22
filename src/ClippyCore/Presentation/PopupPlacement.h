#pragma once

#include <windows.h>

namespace clippy::presentation
{
/// How the popup is positioned: Tray when opened from the tray icon, Launcher otherwise (hotkey, app launch).
enum class PopupAnchor
{
    /// Like a tray flyout: against the taskbar edge, under the icon.
    Tray,

    /// Like a launcher: centered, a little above the middle of the screen.
    Launcher,
};

/// The screen the popup opens on, in physical pixels.
struct PopupLayout
{
    /// Work area of the target monitor: the screen minus the taskbar.
    RECT workArea{};

    /// Tray icon center or mouse position.
    POINT anchor{};

    /// Monitor DPI divided by 96.
    double scale = 1.0;

    PopupAnchor mode = PopupAnchor::Launcher;
};

/// Size of the popup in device-independent pixels.
struct PopupSize
{
    int width = 840;
    int height = 540;

    /// Kept free between the popup and the work-area edges.
    int margin = 12;
};

/// The popup rectangle in physical pixels, always inside the work area; it shrinks on screens too small for
/// size. Tray puts it at the top or bottom of the work area, whichever is nearer to anchor, horizontally centered
/// on anchor where possible.
///
/// Pure geometry, so it is unit-tested with fake monitor layouts.
[[nodiscard]] RECT PlacePopup(const PopupLayout& layout, const PopupSize& size = {});
}  // namespace clippy::presentation
