#pragma once

#include "Shell/MessageWindow.h"

#include "ClippyCore/Domain/Settings.h"

#include <functional>

namespace clippy::shell
{
/// A system-wide keyboard shortcut (RegisterHotKey) that works whichever app has focus and can be changed while
/// Clippy runs. Released again when the object is destroyed.
class GlobalHotkey
{
public:
    /// Registers hotkey through window, which must outlive this object; onPressed runs on the UI thread. A hotkey
    /// that isn't IsSet() registers nothing. Registration fails quietly when another app owns the combination.
    GlobalHotkey(MessageWindow& window, Hotkey hotkey, std::function<void()> onPressed);
    ~GlobalHotkey();
    GlobalHotkey(const GlobalHotkey&) = delete;
    GlobalHotkey& operator=(const GlobalHotkey&) = delete;

    /// Switches to another combination; "none" (not IsSet()) just releases the current one. Returns false when
    /// the new combination belongs to another app; no shortcut is active then.
    bool Change(Hotkey hotkey);

    /// False when no combination is set or the one set belongs to another app; onPressed is never called then.
    [[nodiscard]] bool IsRegistered() const noexcept { return m_registered; }

private:
    void Unregister() noexcept;

    MessageWindow& m_window;
    int m_id = 0;
    bool m_registered = false;
};
}  // namespace clippy::shell
