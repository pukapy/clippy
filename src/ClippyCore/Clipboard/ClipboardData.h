#pragma once

#include "ClippyCore/Foundation/Bytes.h"

#include <windows.h>

#include <string_view>

namespace clippy::clipboard
{
/// One clipboard format and its content, byte for byte as it sits in the clipboard's global memory block: the unit
/// both reading and writing work with.
struct ClipboardData
{
    /// Standard (CF_UNICODETEXT, ...) or registered (see ClipboardFormats.h).
    UINT format = 0;

    Bytes bytes;
};

/// CF_UNICODETEXT with its terminating NUL.
[[nodiscard]] ClipboardData UnicodeText(std::wstring_view text);

/// A format whose content is a single DWORD (e.g. "Preferred DropEffect").
[[nodiscard]] ClipboardData DwordValue(UINT format, DWORD value);
}  // namespace clippy::clipboard
