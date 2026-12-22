#include "pch.h"
#include "Shell/GlobalHotkey.h"

namespace clippy::shell
{
// The id stays the same across Change(), so this one WM_HOTKEY subscription keeps working.
GlobalHotkey::GlobalHotkey(MessageWindow& window, Hotkey hotkey, std::function<void()> onPressed)
    : m_window(window), m_id(window.ReserveId())
{
    m_window.Subscribe(
        WM_HOTKEY, [id = m_id, onPressed = std::move(onPressed)](WPARAM hotkeyId, LPARAM) -> std::optional<LRESULT> {
            if (static_cast<int>(hotkeyId) != id)
            {
                return std::nullopt;
            }
            onPressed();
            return 0;
        });
    Change(hotkey);
}

GlobalHotkey::~GlobalHotkey()
{
    Unregister();
}

// MOD_NOREPEAT: holding the keys down fires once, not on every key repeat.
bool GlobalHotkey::Change(Hotkey hotkey)
{
    Unregister();
    if (!hotkey.IsSet())
    {
        return true;
    }
    m_registered = RegisterHotKey(m_window.Handle(), m_id, hotkey.modifiers | MOD_NOREPEAT, hotkey.key) != FALSE;
    return m_registered;
}

void GlobalHotkey::Unregister() noexcept
{
    if (m_registered)
    {
        UnregisterHotKey(m_window.Handle(), m_id);
        m_registered = false;
    }
}
}  // namespace clippy::shell
