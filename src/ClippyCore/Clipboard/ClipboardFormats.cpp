#include "ClippyCore/Clipboard/ClipboardFormats.h"

#pragma comment(lib, "user32.lib")

// Each id is cached in a function-local static: initialization is thread-safe and happens on first use.

namespace clippy::clipboard::formats
{
namespace
{
UINT Registered(const wchar_t* name) noexcept
{
    return RegisterClipboardFormatW(name);
}
}  // namespace

UINT Html()
{
    static const UINT id = Registered(L"HTML Format");
    return id;
}

UINT Rtf()
{
    static const UINT id = Registered(L"Rich Text Format");
    return id;
}

UINT Png()
{
    static const UINT id = Registered(L"PNG");
    return id;
}

UINT PreferredDropEffect()
{
    static const UINT id = Registered(L"Preferred DropEffect");
    return id;
}

UINT ExcludeFromMonitoring()
{
    static const UINT id = Registered(L"ExcludeClipboardContentFromMonitorProcessing");
    return id;
}

UINT ViewerIgnore()
{
    static const UINT id = Registered(L"Clipboard Viewer Ignore");
    return id;
}

UINT CanIncludeInHistory()
{
    static const UINT id = Registered(L"CanIncludeInClipboardHistory");
    return id;
}
}  // namespace clippy::clipboard::formats
