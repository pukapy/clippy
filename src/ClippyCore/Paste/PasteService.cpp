#include "ClippyCore/Paste/PasteService.h"

#include "ClippyCore/Foundation/Log.h"
#include "ClippyCore/Paste/ClipboardPayload.h"

namespace clippy::paste
{
PasteService::PasteService(IClipRepository& clips, imaging::ImageCodec& codec, clipboard::IClipboardWriter& clipboard,
                           platform::IInputSimulator& input) noexcept
    : m_clips(clips), m_codec(codec), m_clipboard(clipboard), m_input(input)
{
}

std::optional<DWORD> PasteService::Paste(ClipId id, PasteMode mode, HWND target)
{
    const std::optional<ClipRecord> clip = m_clips.Find(id);
    if (!clip)
    {
        return std::nullopt;
    }

    const auto payload = BuildClipboardPayload(m_clips, *clip, mode == PasteMode::PlainText, m_codec);
    if (payload.empty())
    {
        log::Warning(L"The clip's content is missing from the history; nothing was pasted");
        return std::nullopt;
    }
    const std::optional<DWORD> sequence = m_clipboard.Write(payload);
    if (!sequence)
    {
        log::Warning(L"Couldn't write to the clipboard (another app may be holding it); nothing was pasted");
        return std::nullopt;
    }
    m_clips.MarkUsed(id);

    if (mode != PasteMode::CopyOnly && target != nullptr)
    {
        // Hand the foreground back while Clippy still owns it; the keystrokes follow once it has arrived.
        m_input.Activate(target);
        m_input.PasteInto(target);
    }
    return sequence;
}
}  // namespace clippy::paste
