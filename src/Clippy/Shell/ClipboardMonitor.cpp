#include "pch.h"
#include "Shell/ClipboardMonitor.h"

namespace clippy::shell
{
namespace
{
// A short timer debounces bursts: many apps write their formats in several passes, each raising WM_CLIPBOARDUPDATE.
constexpr std::chrono::milliseconds kSettleDelay{ 60 };
constexpr std::chrono::milliseconds kRetryDelay{ 50 };
constexpr int kMaxRetries = 10;
}  // namespace

ClipboardMonitor::ClipboardMonitor(MessageWindow& window, ChangeHandler onChange)
    : m_window(window), m_onChange(std::move(onChange)), m_timer(static_cast<UINT_PTR>(window.ReserveId()))
{
    m_window.Subscribe(WM_CLIPBOARDUPDATE, [this](WPARAM, LPARAM) -> std::optional<LRESULT> {
        m_retries = 0;
        SetTimer(m_window.Handle(), m_timer, static_cast<UINT>(kSettleDelay.count()),
                 nullptr);  // restarting it debounces bursts
        return 0;
    });
    m_window.Subscribe(WM_TIMER, [this](WPARAM timer, LPARAM) -> std::optional<LRESULT> {
        if (timer != m_timer)
        {
            return std::nullopt;
        }
        KillTimer(m_window.Handle(), m_timer);
        OnSettled();
        return 0;
    });

    if (!AddClipboardFormatListener(m_window.Handle()))
    {
        ThrowLastWin32Error("Listen for clipboard changes");
    }
}

ClipboardMonitor::~ClipboardMonitor()
{
    RemoveClipboardFormatListener(m_window.Handle());
    KillTimer(m_window.Handle(), m_timer);
}

void ClipboardMonitor::OnSettled()
{
    if (GetClipboardSequenceNumber() == m_ignoredSequence)
    {
        return;
    }
    const bool handled = !m_onChange || m_onChange();
    if (!handled && ++m_retries <= kMaxRetries)
    {
        SetTimer(m_window.Handle(), m_timer, static_cast<UINT>(kRetryDelay.count()), nullptr);
    }
}
}  // namespace clippy::shell
