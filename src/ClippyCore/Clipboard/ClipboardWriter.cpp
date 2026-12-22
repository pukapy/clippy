#include "ClippyCore/Clipboard/ClipboardWriter.h"

#include <algorithm>
#include <chrono>
#include <cstring>

namespace clippy::clipboard
{
namespace
{
constexpr int kOpenAttempts = 12;
constexpr std::chrono::milliseconds kRetryDelay{ 15 };

/// Another app may hold the clipboard for a few milliseconds, so opening it is retried briefly.
bool OpenWithRetry(HWND owner) noexcept
{
    for (int attempt = 0; attempt < kOpenAttempts; ++attempt)
    {
        if (OpenClipboard(owner))
        {
            return true;
        }
        Sleep(static_cast<DWORD>(kRetryDelay.count()));
    }
    return false;
}

/// Hands one format to the clipboard, which takes ownership of the memory on success.
bool Place(const ClipboardData& data) noexcept
{
    // At least one byte: a zero-byte moveable block is created already discarded and cannot be locked.
    // Zero-initialized, so even an empty format hands over defined bytes.
    HGLOBAL memory = GlobalAlloc(GHND, std::max<std::size_t>(data.bytes.size(), 1));
    if (memory == nullptr)
    {
        return false;
    }
    void* target = GlobalLock(memory);
    if (target == nullptr)
    {
        GlobalFree(memory);
        return false;
    }
    if (!data.bytes.empty())
    {
        std::memcpy(target, data.bytes.data(), data.bytes.size());
    }
    GlobalUnlock(memory);

    if (SetClipboardData(data.format, memory) == nullptr)
    {
        GlobalFree(memory);
        return false;
    }
    return true;
}
}  // namespace

ClipboardWriter::ClipboardWriter(HWND owner) noexcept : m_owner(owner)
{
}

std::optional<DWORD> ClipboardWriter::Write(std::span<const ClipboardData> data)
{
    if (data.empty())
    {
        return std::nullopt;  // nothing to offer: leave the user's clipboard as it is
    }
    if (!OpenWithRetry(m_owner))
    {
        return std::nullopt;
    }
    bool placedAny = false;
    if (EmptyClipboard())
    {
        for (const ClipboardData& item : data)
        {
            placedAny = Place(item) || placedAny;  // Place() first: one rejected format must not skip the rest
        }
    }
    CloseClipboard();
    if (!placedAny)
    {
        return std::nullopt;
    }
    return GetClipboardSequenceNumber();
}
}  // namespace clippy::clipboard
