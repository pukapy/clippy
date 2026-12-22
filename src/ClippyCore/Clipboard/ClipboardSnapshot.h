#pragma once

#include "ClippyCore/Domain/Clip.h"

#include <windows.h>

#include <optional>
#include <string>

namespace clippy::clipboard
{
/// Raw clipboard content Clippy may keep, and who copied it, taken in one short visit to the clipboard. Payloads are
/// byte for byte what the clipboard held.
///
/// Produced on the UI thread by ClipboardReader, consumed on the capture thread by ClipFactory.
struct ClipboardSnapshot
{
    /// GetClipboardSequenceNumber() when it was read.
    DWORD sequence = 0;

    /// Who copied it; appName is filled in later, by the capture pipeline.
    ClipSource source;

    // ClipboardReader fills one kind only: text (with html and rtf when offered), an image (png, else dib) or
    // fileDrop. ClipFactory applies the same priority (files, text, image) when a snapshot holds several.
    std::optional<std::wstring> text;

    /// "HTML Format": UTF-8 behind a header of offsets (Version, StartHTML, ...).
    std::optional<Bytes> html;

    /// "Rich Text Format".
    std::optional<Bytes> rtf;

    /// "PNG", as browsers and modern apps offer images.
    std::optional<Bytes> png;

    /// CF_DIBV5 or CF_DIB payload, read only when there is no PNG.
    std::optional<Bytes> dib;

    /// CF_HDROP; see FileDrop.h.
    std::optional<Bytes> fileDrop;

    /// "Preferred DropEffect" next to fileDrop. DROPEFFECT_MOVE (2) means the files were cut.
    std::optional<DWORD> dropEffect;
};
}  // namespace clippy::clipboard
