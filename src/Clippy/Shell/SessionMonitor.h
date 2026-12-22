#pragma once

#include "Shell/MessageWindow.h"

#include <functional>

namespace clippy::shell
{
/// Tells when someone else may get to this Windows session's screen: it was locked (Win+L, or the screen timed out
/// into the lock screen), another user switched in, a remote session disconnected, or the PC is going to sleep.
/// Clippy's lock locks itself then.
///
/// UI thread only.
class SessionMonitor
{
public:
    /// Listens through window, which must outlive this object; onAway runs on the UI thread. When Windows refuses
    /// to report session changes, the failure is logged and only sleep is reported.
    SessionMonitor(MessageWindow& window, std::function<void()> onAway);
    ~SessionMonitor();
    SessionMonitor(const SessionMonitor&) = delete;
    SessionMonitor& operator=(const SessionMonitor&) = delete;

private:
    HWND m_window = nullptr;
    bool m_registered = false;
};
}  // namespace clippy::shell
