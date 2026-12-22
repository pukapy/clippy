#pragma once

#include "Shell/MessageWindow.h"

#include <functional>
#include <optional>
#include <string>
#include <string_view>

namespace clippy::shell
{
/// Owns the notification-area (tray) icon: shows and updates it, reports clicks, and puts it back when Explorer
/// restarts.
class TrayIcon
{
public:
    /// What the icon reports, with the anchor point in screen coordinates. Either callback may be empty.
    struct Handlers
    {
        /// Left click, or Enter/Space on the focused icon.
        std::function<void(POINT)> onClick;

        /// Right click, or Shift+F10 / the menu key.
        std::function<void(POINT)> onContextMenu;
    };

    /// Subscribes to window, which must outlive the icon. Nothing appears until the first Show().
    TrayIcon(MessageWindow& window, Handlers handlers);
    ~TrayIcon();
    TrayIcon(const TrayIcon&) = delete;
    TrayIcon& operator=(const TrayIcon&) = delete;

    /// Adds the icon, or updates it. The icon is not owned: it must stay valid for as long as it is shown,
    /// because it is shown again after an Explorer restart.
    void Show(HICON icon, std::wstring_view tooltip);

    /// A Windows notification attributed to the tray icon. Does nothing before the first Show(); Windows holds
    /// it back during quiet time (Focus assist, the first hour after sign-in).
    void Notify(std::wstring_view title, std::wstring_view message);

    /// Where the icon is on screen; nullopt while it sits in the hidden overflow area.
    [[nodiscard]] std::optional<RECT> Bounds() const;

private:
    /// A NOTIFYICONDATA naming this icon (window + id), ready for the flags of one call.
    [[nodiscard]] NOTIFYICONDATAW Identity() const noexcept;
    void Remove() noexcept;

    MessageWindow& m_window;
    Handlers m_handlers;
    UINT m_callbackMessage = 0;
    bool m_added = false;

    /// What Show() last displayed, for re-adding after Explorer restarts.
    HICON m_icon = nullptr;

    std::wstring m_tooltip;
};
}  // namespace clippy::shell
