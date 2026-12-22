#include "ClippyCore/Platform/ClipboardOwner.h"

#include "ClippyCore/Platform/ProcessInfo.h"

#include <windows.h>

#include <algorithm>
#include <filesystem>

namespace clippy::platform
{
namespace
{
constexpr int kMaxTitleLength = 256;

DWORD ProcessOf(HWND window) noexcept
{
    DWORD processId = 0;
    if (window != nullptr)
    {
        GetWindowThreadProcessId(window, &processId);
    }
    return processId;
}
}  // namespace

// The clipboard owner is a window of the copying app; some apps hand the clipboard to a window that is gone a moment
// later, so the foreground window serves as the fallback.
ClipSource DescribeClipboardOwner()
{
    const HWND foreground = GetForegroundWindow();
    DWORD processId = ProcessOf(GetClipboardOwner());
    if (processId == 0)
    {
        processId = ProcessOf(foreground);  // the owner window may already be gone
    }

    ClipSource source;
    if (processId != 0)
    {
        source.exePath = QueryProcessImagePath(processId);
        source.exeName = std::filesystem::path(source.exePath).filename().wstring();
    }
    if (foreground != nullptr)
    {
        wchar_t title[kMaxTitleLength] = {};
        const int length = GetWindowTextW(foreground, title, kMaxTitleLength);
        source.windowTitle.assign(title, static_cast<std::size_t>(std::max(length, 0)));
    }
    return source;
}
}  // namespace clippy::platform
