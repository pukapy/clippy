#pragma once

#include <functional>
#include <string>

namespace clippy::views
{
/// What each entry does. Actions run on the UI thread. Entries whose action is empty are left out of the menu, so
/// the caller decides which ones a clip gets (no "Paste as plain text" for a picture, say).
struct ClipMenuActions
{
    std::function<void()> paste;
    std::function<void()> pastePlainText;
    std::function<void()> copy;

    /// Opens a link in the browser, or shows files in Explorer.
    std::function<void()> open;

    /// "Open link" or "Show in folder".
    std::wstring openLabel;

    const wchar_t* openGlyph = nullptr;

    /// For pictures with text in them.
    std::function<void()> copyRecognizedText;

    std::function<void()> togglePin;
    std::function<void()> remove;

    /// Stops recording the app the clip came from.
    std::function<void()> excludeApp;

    /// That app, as the menu names it.
    std::wstring appName;
};

/// The right-click menu for one result row, ready to show with ShowAt().
///
/// Builds the menu only. What each entry does is supplied by the caller, so the menu knows nothing about pasting,
/// pinning or storage. UI thread only.
/// @param pinned  Whether the clip is pinned (the menu offers "Unpin" instead of "Pin").
[[nodiscard]] winrt::Microsoft::UI::Xaml::Controls::MenuFlyout BuildClipContextMenu(bool pinned,
                                                                                    ClipMenuActions actions);
}  // namespace clippy::views
