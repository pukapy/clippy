#pragma once

#include "ClippyCore/Clipboard/ClipboardData.h"

#include <optional>
#include <span>

namespace clippy::clipboard
{
/// Port: replacing the clipboard content.
///
/// PasteService depends on this interface. ClipboardWriter implements it on Windows, and the tests use
/// FakeClipboardWriter, so paste logic is tested without touching the real clipboard.
class IClipboardWriter
{
public:
    virtual ~IClipboardWriter() = default;

    /// Replaces the whole clipboard content with these formats, placed in the order given. May block briefly
    /// while another app holds the clipboard.
    ///
    /// Returns the clipboard sequence number (GetClipboardSequenceNumber) right after the change; the caller
    /// uses it to recognize, and skip, the clipboard notification its own write causes. Returns nullopt when
    /// nothing was placed: the clipboard stayed busy (content unchanged), or every format was rejected (the
    /// clipboard may then be left empty).
    virtual std::optional<DWORD> Write(std::span<const ClipboardData> data) = 0;
};
}  // namespace clippy::clipboard
