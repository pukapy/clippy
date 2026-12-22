#pragma once

#include "Shell/MessageWindow.h"

#include <functional>

namespace clippy::shell
{
/// Notices clipboard changes through AddClipboardFormatListener and reports each one once the content has settled
/// (apps often write formats in several passes). Retries a few times while another app still holds the clipboard.
class ClipboardMonitor
{
public:
    /// Return false when the clipboard could not be read yet; the monitor then tries again shortly.
    using ChangeHandler = std::function<bool()>;

    /// Starts listening through window, which must outlive the monitor. onChange runs on the UI thread.
    /// Throws clippy::Error when Windows refuses the clipboard listener.
    ClipboardMonitor(MessageWindow& window, ChangeHandler onChange);
    ~ClipboardMonitor();
    ClipboardMonitor(const ClipboardMonitor&) = delete;
    ClipboardMonitor& operator=(const ClipboardMonitor&) = delete;

    /// Skips the change with this clipboard sequence number: Clippy made it itself, pasting from the history.
    void IgnoreChange(DWORD sequence) noexcept { m_ignoredSequence = sequence; }

private:
    /// The settle timer fired: report the change, or schedule a retry if the handler couldn't read it yet.
    void OnSettled();

    MessageWindow& m_window;
    ChangeHandler m_onChange;
    UINT_PTR m_timer = 0;
    int m_retries = 0;
    DWORD m_ignoredSequence = 0;
};
}  // namespace clippy::shell
