#pragma once

#include "ClippyCore/Clipboard/IClipboardWriter.h"
#include "ClippyCore/Domain/IClipRepository.h"
#include "ClippyCore/Paste/PasteMode.h"
#include "ClippyCore/Platform/IInputSimulator.h"

#include <optional>

namespace clippy::imaging
{
class ImageCodec;
}

namespace clippy::paste
{
/// Use case: puts a stored clip back and pastes it where the user was working.
///
/// It reaches the history, the clipboard and input only through ports (IClipRepository, IClipboardWriter,
/// IInputSimulator), so the whole flow is unit-tested with fakes. Used on the UI thread, where the codec lives; all
/// four dependencies must outlive it.
class PasteService
{
public:
    PasteService(IClipRepository& clips, imaging::ImageCodec& codec, clipboard::IClipboardWriter& clipboard,
                 platform::IInputSimulator& input) noexcept;

    /// Puts the clip on the clipboard, moves it to the top of the history and, unless mode is CopyOnly or
    /// target is null, brings target to the front and types Ctrl+V into it (asynchronously, see
    /// IInputSimulator::PasteInto). Call it before hiding the popup: only the foreground app may hand the
    /// foreground on.
    ///
    /// Returns the clipboard sequence number of the change, so the caller can skip the notification it causes,
    /// or nullopt when the clip no longer exists or the clipboard could not be written; the history is then
    /// unchanged.
    /// Throws clippy::Error when the clip cannot be read back from the history or its image cannot be decoded.
    std::optional<DWORD> Paste(ClipId id, PasteMode mode, HWND target);

private:
    IClipRepository& m_clips;
    imaging::ImageCodec& m_codec;
    clipboard::IClipboardWriter& m_clipboard;
    platform::IInputSimulator& m_input;
};
}  // namespace clippy::paste
