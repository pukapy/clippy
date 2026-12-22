#pragma once

#include <windows.h>

#include <functional>

namespace clippy::shell
{
/// Watches which window has the foreground, for two reasons:
///  - It remembers the last window of another app that could take a paste, so a paste can go back there even
///    when the popup was opened from the tray (which briefly makes the taskbar the foreground window).
///  - It reports every switch to another app, which is how the popup knows the user clicked elsewhere.
/// One instance at a time: the hook callback finds it through a static pointer.
class ForegroundTracker
{
public:
    /// Called on this thread when a window of another app has come to the foreground. tick is when that happened
    /// (GetTickCount): the notification is queued, so it can arrive after things this app did later.
    using SwitchHandler = std::function<void(DWORD tick)>;

    /// Starts watching foreground changes. The hook is delivered through this thread's message loop, so
    /// onSwitchedToOtherApp runs from it too.
    explicit ForegroundTracker(SwitchHandler onSwitchedToOtherApp = {});
    ~ForegroundTracker();
    ForegroundTracker(const ForegroundTracker&) = delete;
    ForegroundTracker& operator=(const ForegroundTracker&) = delete;

    /// The current foreground window if it can receive a paste, otherwise the last one that could
    /// (nullptr when none has been seen yet).
    [[nodiscard]] HWND PasteTarget() const;

private:
    static void CALLBACK OnForegroundChanged(HWINEVENTHOOK hook, DWORD event, HWND window, LONG objectId, LONG childId,
                                             DWORD thread, DWORD time);

    static ForegroundTracker* s_instance;
    SwitchHandler m_onSwitch;
    HWINEVENTHOOK m_hook = nullptr;
    HWND m_lastTarget = nullptr;
};
}  // namespace clippy::shell
