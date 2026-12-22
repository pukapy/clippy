#pragma once

#include <windows.h>

namespace clippy::clipboard::formats
{
// Registered clipboard formats Clippy reads or writes. Each function returns the id Windows assigned to the
// format's name at run time (RegisterClipboardFormat): the same in every process of the session, and 0 only if
// registration failed (practically impossible). Each id is looked up once and cached; safe to call from any
// thread.

/// Registered as "HTML Format".
[[nodiscard]] UINT Html();

/// Registered as "Rich Text Format".
[[nodiscard]] UINT Rtf();

/// Registered as "PNG".
[[nodiscard]] UINT Png();

/// Registered as "Preferred DropEffect": whether files were copied or cut.
[[nodiscard]] UINT PreferredDropEffect();

// Privacy markers: password managers and similar apps add one of these to ask clipboard history tools,
// Windows' own included, not to record the content. Clippy honors all three.

/// Registered as "ExcludeClipboardContentFromMonitorProcessing".
[[nodiscard]] UINT ExcludeFromMonitoring();

/// Registered as "Clipboard Viewer Ignore".
[[nodiscard]] UINT ViewerIgnore();

/// Registered as "CanIncludeInClipboardHistory". Its DWORD value 0 keeps the content out of the history.
[[nodiscard]] UINT CanIncludeInHistory();
}  // namespace clippy::clipboard::formats
