#include "pch.h"
#include "Shell/ForegroundTracker.h"

#include "ClippyCore/Platform/PasteTarget.h"

namespace clippy::shell
{
ForegroundTracker* ForegroundTracker::s_instance = nullptr;

// An out-of-context WinEvent hook: Windows calls back on this thread through its message loop, with no DLL injected
// into other processes. WINEVENT_SKIPOWNPROCESS keeps Clippy's own windows (the popup, its menus and drop-downs) out
// of it, so every callback is a switch to another app.
ForegroundTracker::ForegroundTracker(SwitchHandler onSwitchedToOtherApp) : m_onSwitch(std::move(onSwitchedToOtherApp))
{
    s_instance = this;
    if (const HWND current = GetForegroundWindow(); platform::IsPasteTarget(current))
    {
        m_lastTarget = current;
    }
    m_hook =
        SetWinEventHook(EVENT_SYSTEM_FOREGROUND, EVENT_SYSTEM_FOREGROUND, nullptr,
                        &ForegroundTracker::OnForegroundChanged, 0, 0, WINEVENT_OUTOFCONTEXT | WINEVENT_SKIPOWNPROCESS);
}

ForegroundTracker::~ForegroundTracker()
{
    if (m_hook != nullptr)
    {
        UnhookWinEvent(m_hook);
    }
    s_instance = nullptr;
}

HWND ForegroundTracker::PasteTarget() const
{
    const HWND current = GetForegroundWindow();
    return platform::IsPasteTarget(current) ? current : m_lastTarget;
}

void CALLBACK ForegroundTracker::OnForegroundChanged(HWINEVENTHOOK, DWORD, HWND window, LONG objectId, LONG, DWORD,
                                                     DWORD time)
{
    if (s_instance == nullptr || objectId != OBJID_WINDOW)
    {
        return;
    }
    if (platform::IsPasteTarget(window))
    {
        s_instance->m_lastTarget = window;
    }
    if (s_instance->m_onSwitch)
    {
        s_instance->m_onSwitch(time);
    }
}
}  // namespace clippy::shell
