#include "pch.h"
#include "Shell/TrayMenu.h"

namespace clippy::shell
{
namespace
{
UINT CheckedIf(bool condition) noexcept
{
    return condition ? MF_CHECKED : MF_UNCHECKED;
}
}  // namespace

// TPM_RETURNCMD makes the menu modal and returns the choice directly, keeping the command handling in one place.
TrayCommand ShowTrayMenu(HWND owner, POINT at, const TrayMenuState& state)
{
    HMENU menu = CreatePopupMenu();
    if (menu == nullptr)
    {
        return TrayCommand::None;
    }
    // A tab separates an item's text from the right-aligned shortcut text.
    const std::wstring open = state.shortcut.empty() ? L"Open Clippy" : L"Open Clippy\t" + state.shortcut;
    AppendMenuW(menu, MF_STRING, static_cast<UINT_PTR>(TrayCommand::Open), open.c_str());
    AppendMenuW(menu, MF_SEPARATOR, 0, nullptr);
    AppendMenuW(menu, MF_STRING | CheckedIf(state.recordingPaused), static_cast<UINT_PTR>(TrayCommand::TogglePause),
                L"Pause recording");
    AppendMenuW(menu, MF_STRING | CheckedIf(state.launchesAtSignIn),
                static_cast<UINT_PTR>(TrayCommand::ToggleLaunchAtSignIn), L"Start with Windows");
    AppendMenuW(menu, MF_SEPARATOR, 0, nullptr);
    AppendMenuW(menu, MF_STRING, static_cast<UINT_PTR>(TrayCommand::Settings), L"Settings…");
    AppendMenuW(menu, MF_STRING, static_cast<UINT_PTR>(TrayCommand::ClearHistory), L"Clear history…");
    AppendMenuW(menu, MF_SEPARATOR, 0, nullptr);
    AppendMenuW(menu, MF_STRING, static_cast<UINT_PTR>(TrayCommand::Support), L"Support Clippy: buy me a coffee");
    AppendMenuW(menu, MF_STRING, static_cast<UINT_PTR>(TrayCommand::Quit), L"Quit Clippy");
    SetMenuDefaultItem(menu, static_cast<UINT>(TrayCommand::Open), FALSE);

    // The owner must be the foreground window, or the menu would not close when the user clicks elsewhere.
    SetForegroundWindow(owner);
    UINT flags = TPM_RETURNCMD | TPM_RIGHTBUTTON | TPM_NONOTIFY | TPM_BOTTOMALIGN;
    flags |= GetSystemMetrics(SM_MENUDROPALIGNMENT) != 0 ? TPM_RIGHTALIGN : TPM_LEFTALIGN;
    const auto command = static_cast<TrayCommand>(TrackPopupMenuEx(menu, flags, at.x, at.y, owner, nullptr));
    PostMessageW(owner, WM_NULL, 0, 0);
    DestroyMenu(menu);
    return command;
}
}  // namespace clippy::shell
