#pragma once

#include "ClippyCore/Clipboard/IClipboardWriter.h"

namespace clippy::clipboard
{
/// IClipboardWriter on the Windows clipboard. While another app holds the clipboard, opening it is retried for up
/// to about 180 ms, blocking the calling thread.
class ClipboardWriter final : public IClipboardWriter
{
public:
    /// owner becomes the clipboard owner and must still be a valid window whenever Write runs; without a window
    /// Windows rejects SetClipboardData.
    explicit ClipboardWriter(HWND owner) noexcept;

    std::optional<DWORD> Write(std::span<const ClipboardData> data) override;

private:
    HWND m_owner = nullptr;
};
}  // namespace clippy::clipboard
