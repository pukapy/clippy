#pragma once

#include <cstdint>

namespace clippy::presentation
{
/// What a key pressed in the popup's search box asks for: the shortcuts the README lists, and None for keys that are
/// typed into the box.
enum class SearchCommand
{
    /// Not a shortcut: the key goes to the search box.
    None,

    /// Up: the clip above.
    SelectPrevious,

    /// Down: the clip below.
    SelectNext,

    /// PageUp: kPageSize clips up.
    PageUp,

    /// PageDown: kPageSize clips down.
    PageDown,

    /// Enter: paste into the app the user was in.
    Paste,

    /// Shift+Enter: paste the text without its formatting.
    PastePlainText,

    /// Ctrl+Enter: put the clip back on the clipboard without pasting it.
    CopyOnly,

    /// Tab: the next filter.
    NextFilter,

    /// Shift+Tab: the previous filter.
    PreviousFilter,

    /// Esc while the box holds a query: clear it.
    ClearQuery,

    /// Esc with an empty box: close the popup.
    Close,

    /// Ctrl+O: open the link, or show the files in their folder.
    Open,

    /// Ctrl+P: pin or unpin the clip.
    TogglePin,

    /// Del at the end of the query: delete the clip.
    Delete,

    /// Ctrl+,: open the settings.
    ShowSettings,
};

/// How many clips PageUp and PageDown move the selection by.
inline constexpr int kPageSize = 8;

/// A key pressed in the search box, with the state of the box that decides what it means.
struct SearchKeyPress
{
    /// Windows virtual-key code (VK_*).
    std::uint32_t key = 0;

    bool control = false;
    bool shift = false;

    /// Esc clears a query before it closes the popup.
    bool queryEmpty = true;

    /// Del deletes the selected clip only from the end of the query; anywhere else it deletes a character.
    bool caretAtEnd = true;
};

/// What the key press asks for. Pure, so every shortcut is covered by unit tests.
[[nodiscard]] SearchCommand MapSearchKey(const SearchKeyPress& press) noexcept;
}  // namespace clippy::presentation
