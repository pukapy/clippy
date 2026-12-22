#pragma once

#include <windows.h>

namespace clippy::shell
{
/// One Clippy per Windows session: tells the first Clippy of a session from later launches, through a named mutex
/// held for this object's life. A later launch asks the first one to show itself.
class SingleInstance
{
public:
    /// @param mutexName  A name in the session namespace ("Local\..."), so other users' sessions don't interfere.
    explicit SingleInstance(const wchar_t* mutexName);
    ~SingleInstance();
    SingleInstance(const SingleInstance&) = delete;
    SingleInstance& operator=(const SingleInstance&) = delete;

    /// False when another Clippy is already running in this session.
    [[nodiscard]] bool IsFirst() const noexcept { return m_first; }

    /// Asks the running Clippy whose message window has exactly this title (InstanceIdentity::windowTitle) to
    /// show its popup, so a launch of the installed app never reaches a UI test instance, or the other way round.
    /// A process the user just started may bring a window to the front; this hands that right over to the
    /// running instance. Does nothing when no such window exists.
    static void ShowRunningInstance(const wchar_t* windowTitle);

private:
    HANDLE m_mutex = nullptr;
    bool m_first = false;
};
}  // namespace clippy::shell
