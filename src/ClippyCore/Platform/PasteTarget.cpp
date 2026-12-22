#include "ClippyCore/Platform/PasteTarget.h"

#include <algorithm>
#include <array>
#include <string_view>

namespace clippy::platform
{
namespace
{
/// Class names of shell surfaces that briefly take the foreground (taskbar, tray overflow, task switcher) but are
/// never where the user wants a paste to go.
constexpr std::array<std::wstring_view, 9> kShellWindowClasses = {
    L"Shell_TrayWnd",
    L"Shell_SecondaryTrayWnd",
    L"NotifyIconOverflowWindow",
    L"TopLevelWindowForOverflowXamlIsland",
    L"Shell_InputSwitchTopLevelWindow",
    L"XamlExplorerHostIslandWindow",
    L"ForegroundStaging",
    L"MultitaskingViewFrame",
    L"TaskSwitcherWnd",
};

bool IsShellWindow(HWND window)
{
    wchar_t className[128] = {};
    const int length = GetClassNameW(window, className, static_cast<int>(std::size(className)));
    const std::wstring_view name(className, static_cast<std::size_t>(std::max(length, 0)));
    return std::ranges::any_of(kShellWindowClasses, [&](std::wstring_view shellClass) {
        return CompareStringOrdinal(name.data(), static_cast<int>(name.size()), shellClass.data(),
                                    static_cast<int>(shellClass.size()), TRUE) == CSTR_EQUAL;
    });
}
}  // namespace

bool IsPasteTarget(HWND window)
{
    if (window == nullptr || !IsWindow(window) || !IsWindowVisible(window))
    {
        return false;
    }
    DWORD processId = 0;
    GetWindowThreadProcessId(window, &processId);
    return processId != GetCurrentProcessId() && !IsShellWindow(window);
}
}  // namespace clippy::platform
