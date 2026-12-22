#include "ClippyCore/Clipboard/ClipboardReader.h"

#include "ClippyCore/Clipboard/ClipboardFormats.h"
#include "ClippyCore/Domain/ContentDetection.h"
#include "ClippyCore/Foundation/ScopeExit.h"
#include "ClippyCore/Foundation/Text.h"
#include "ClippyCore/Platform/ClipboardOwner.h"

#include <cstring>

namespace clippy::clipboard
{
namespace
{
bool IsAvailable(UINT format) noexcept
{
    return IsClipboardFormatAvailable(format) != FALSE;
}

/// Copies a format's bytes, or nullopt when it is missing, empty or larger than maxBytes.
std::optional<Bytes> Copy(UINT format, std::size_t maxBytes)
{
    HANDLE handle = GetClipboardData(format);
    if (handle == nullptr)
    {
        return std::nullopt;
    }
    const SIZE_T size = GlobalSize(handle);
    if (size == 0 || size > maxBytes)
    {
        return std::nullopt;
    }
    const auto* data = static_cast<const std::uint8_t*>(GlobalLock(handle));
    if (data == nullptr)
    {
        return std::nullopt;
    }
    Bytes copy(data, data + size);
    GlobalUnlock(handle);
    return copy;
}

/// Stops at the first NUL: the memory block is often larger than the text it holds.
std::wstring TextFromBytes(const Bytes& bytes)
{
    const auto* chars = reinterpret_cast<const wchar_t*>(bytes.data());
    const std::size_t capacity = bytes.size() / sizeof(wchar_t);
    return std::wstring(chars, wcsnlen(chars, capacity));
}

/// The copying app asked clipboard tools not to record this content (see formats::ExcludeFromMonitoring).
bool IsMarkedPrivate()
{
    if (IsAvailable(formats::ExcludeFromMonitoring()) || IsAvailable(formats::ViewerIgnore()))
    {
        return true;
    }
    if (const auto flag = Copy(formats::CanIncludeInHistory(), 64); flag && flag->size() >= sizeof(DWORD))
    {
        DWORD include = 1;
        std::memcpy(&include, flag->data(), sizeof(include));
        return include == 0;
    }
    return false;
}
}  // namespace

ClipboardReader::ClipboardReader(ReadLimits limits) noexcept : m_limits(limits)
{
}

// Only the formats Clippy keeps are requested. Apps such as Excel render formats on demand, so asking for all of
// them could stall the app that owns the clipboard. That is also why the reader already applies ClipFactory's
// precedence (files, then text, then images): it never requests an image that would be thrown away.
ReadResult ClipboardReader::Read(HWND owner) const
{
    ReadResult result;
    if (!OpenClipboard(owner))
    {
        result.outcome = ReadOutcome::Busy;
        return result;
    }
    const ScopeExit closeClipboard([] { CloseClipboard(); });

    ClipboardSnapshot& snapshot = result.snapshot;
    snapshot.sequence = GetClipboardSequenceNumber();
    if (IsMarkedPrivate())
    {
        result.outcome = ReadOutcome::Private;
        return result;
    }
    snapshot.source = platform::DescribeClipboardOwner();
    result.outcome = ReadOutcome::Captured;

    if (IsAvailable(CF_HDROP))
    {
        snapshot.fileDrop = Copy(CF_HDROP, m_limits.maxFileListBytes);
        if (snapshot.fileDrop)
        {
            // Explorer marks files that were cut (Ctrl+X) as "move": they may not stay where they are now.
            if (const auto effect = Copy(formats::PreferredDropEffect(), 64); effect && effect->size() >= 4)
            {
                DWORD value = 0;
                std::memcpy(&value, effect->data(), sizeof(value));
                snapshot.dropEffect = value;
            }
            return result;
        }
    }

    const bool hasImage = IsAvailable(formats::Png()) || IsAvailable(CF_DIBV5) || IsAvailable(CF_DIB);
    if (IsAvailable(CF_UNICODETEXT))
    {
        if (const auto bytes = Copy(CF_UNICODETEXT, m_limits.maxTextBytes))
        {
            std::wstring text = TextFromBytes(*bytes);
            // A lone address next to an image is the image's own address (a browser's "Copy image"): the
            // picture is what the user copied.
            if (!text::IsBlank(text) && !(hasImage && LooksLikeUrl(text)))
            {
                snapshot.text = std::move(text);
                if (IsAvailable(formats::Html()))
                {
                    snapshot.html = Copy(formats::Html(), m_limits.maxRichTextBytes);
                }
                if (IsAvailable(formats::Rtf()))
                {
                    snapshot.rtf = Copy(formats::Rtf(), m_limits.maxRichTextBytes);
                }
                return result;
            }
        }
    }

    if (IsAvailable(formats::Png()))
    {
        snapshot.png = Copy(formats::Png(), m_limits.maxImageBytes);
    }
    if (!snapshot.png)
    {
        const UINT dibFormat = IsAvailable(CF_DIBV5) ? CF_DIBV5 : CF_DIB;
        if (IsAvailable(dibFormat))
        {
            snapshot.dib = Copy(dibFormat, m_limits.maxImageBytes);
        }
    }
    if (!snapshot.png && !snapshot.dib)
    {
        result.outcome = ReadOutcome::Unsupported;
    }
    return result;
}
}  // namespace clippy::clipboard
