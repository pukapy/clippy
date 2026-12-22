#include "pch.h"
#include "Shell/SessionMonitor.h"

#include <wtsapi32.h>

#include <format>

#pragma comment(lib, "wtsapi32.lib")

namespace clippy::shell
{
namespace
{
/// The session changes after which the person at the screen may no longer be the user.
bool IsAway(WPARAM change) noexcept
{
    switch (change)
    {
    case WTS_SESSION_LOCK:
    case WTS_CONSOLE_DISCONNECT:
    case WTS_REMOTE_DISCONNECT:
    case WTS_SESSION_LOGOFF:
        return true;
    default:
        return false;
    }
}
}  // namespace

// Both handlers return nullopt: other subscribers may want the same messages, and DefWindowProc's answer to them
// (grant the power request) is the right one.
SessionMonitor::SessionMonitor(MessageWindow& window, std::function<void()> onAway)
    : m_window(window.Handle()),
      m_registered(WTSRegisterSessionNotification(m_window, NOTIFY_FOR_THIS_SESSION) != FALSE)
{
    if (!m_registered)
    {
        log::Warning(std::format(L"Clippy won't notice the PC being locked: WTSRegisterSessionNotification failed "
                                 L"with error {}",
                                 GetLastError()));
    }
    window.Subscribe(WM_WTSSESSION_CHANGE, [onAway](WPARAM change, LPARAM) -> std::optional<LRESULT> {
        if (IsAway(change))
        {
            onAway();
        }
        return std::nullopt;
    });
    window.Subscribe(WM_POWERBROADCAST, [onAway = std::move(onAway)](WPARAM event, LPARAM) -> std::optional<LRESULT> {
        if (event == PBT_APMSUSPEND)
        {
            onAway();
        }
        return std::nullopt;
    });
}

SessionMonitor::~SessionMonitor()
{
    if (m_registered)
    {
        WTSUnRegisterSessionNotification(m_window);
    }
}
}  // namespace clippy::shell
