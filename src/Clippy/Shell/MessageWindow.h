#pragma once

#include <windows.h>

#include <functional>
#include <optional>
#include <unordered_map>

namespace clippy::shell
{
/// A hidden window that receives Win32 notifications and routes them to subscribers.
///
/// WinUI has no API for the tray, clipboard notifications or global hotkeys. Each of those features is a small class
/// that subscribes here to the messages it needs, so adding one never means editing a central window procedure.
/// Subscribers must not outlive the window.
///
/// The window is top-level rather than message-only, because only top-level windows receive broadcasts such as
/// "TaskbarCreated" and WM_SETTINGCHANGE.
///
/// UI thread only.
class MessageWindow
{
public:
    static constexpr wchar_t kClassName[] = L"Clippy.MessageWindow";

    /// Posted by a second Clippy.exe to ask this instance to show its popup.
    static constexpr UINT kShowPopupMessage = WM_APP + 1;

    /// Returns a result to handle the message, or nullopt to let other subscribers and DefWindowProc see it.
    using Handler = std::function<std::optional<LRESULT>(WPARAM wParam, LPARAM lParam)>;

    /// Creates the window on the calling thread, which must run a message loop. title tells this Clippy's window
    /// from a UI test instance's (InstanceIdentity::windowTitle); a later launch finds it by that title.
    /// Throws clippy::Error when the window cannot be created.
    explicit MessageWindow(const wchar_t* title);
    ~MessageWindow();
    MessageWindow(const MessageWindow&) = delete;
    MessageWindow& operator=(const MessageWindow&) = delete;

    /// Valid for the lifetime of this object.
    [[nodiscard]] HWND Handle() const noexcept { return m_window; }

    /// Adds a handler for message. Several handlers may share a message (WM_TIMER, WM_SETTINGCHANGE); each one
    /// returns nullopt for occurrences that are not its own, such as another subscriber's timer id, because the
    /// order in which they are asked is unspecified.
    void Subscribe(UINT message, Handler handler);

    /// A message id reserved for one subscriber (e.g. the tray icon's callback message).
    [[nodiscard]] UINT ReserveMessage() noexcept { return m_nextPrivateMessage++; }

    /// An id unique to this window, for a subscriber's timer or hotkey.
    [[nodiscard]] int ReserveId() noexcept { return m_nextId++; }

private:
    static LRESULT CALLBACK WindowProc(HWND window, UINT message, WPARAM wParam, LPARAM lParam);

    /// window is passed in rather than read from m_window: during creation (WM_NCCREATE, WM_CREATE)
    /// CreateWindowEx has not returned yet, so m_window is still null.
    LRESULT Dispatch(HWND window, UINT message, WPARAM wParam, LPARAM lParam);

    HWND m_window = nullptr;
    std::unordered_multimap<UINT, Handler> m_handlers;
    UINT m_nextPrivateMessage = WM_APP + 16;
    int m_nextId = 1;
};
}  // namespace clippy::shell
