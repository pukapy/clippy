#include "pch.h"
#include "Shell/TrayIcon.h"

#pragma comment(lib, "shell32.lib")

namespace clippy::shell
{
namespace
{
constexpr UINT kIconId = 1;
}

TrayIcon::TrayIcon(MessageWindow& window, Handlers handlers)
    : m_window(window), m_handlers(std::move(handlers)), m_callbackMessage(window.ReserveMessage())
{
    m_window.Subscribe(m_callbackMessage, [this](WPARAM wParam, LPARAM lParam) -> std::optional<LRESULT> {
        // NOTIFYICON_VERSION_4: the event is in LOWORD(lParam), the anchor point in wParam.
        const UINT event = LOWORD(lParam);
        const POINT anchor{ GET_X_LPARAM(wParam), GET_Y_LPARAM(wParam) };
        if ((event == NIN_SELECT || event == NIN_KEYSELECT) && m_handlers.onClick)
        {
            m_handlers.onClick(anchor);
        }
        else if (event == WM_CONTEXTMENU && m_handlers.onContextMenu)
        {
            m_handlers.onContextMenu(anchor);
        }
        return 0;
    });

    const UINT taskbarCreated = RegisterWindowMessageW(L"TaskbarCreated");
    ChangeWindowMessageFilterEx(m_window.Handle(), taskbarCreated, MSGFLT_ALLOW, nullptr);
    m_window.Subscribe(taskbarCreated, [this](WPARAM, LPARAM) -> std::optional<LRESULT> {
        // Explorer restarted and forgot every tray icon.
        m_added = false;
        if (m_icon != nullptr)
        {
            Show(m_icon, m_tooltip);
        }
        return 0;
    });
}

TrayIcon::~TrayIcon()
{
    Remove();
}

void TrayIcon::Show(HICON icon, std::wstring_view tooltip)
{
    m_icon = icon;
    m_tooltip = tooltip;

    NOTIFYICONDATAW data = Identity();
    data.uFlags = NIF_MESSAGE | NIF_ICON | NIF_TIP | NIF_SHOWTIP;
    data.uCallbackMessage = m_callbackMessage;
    data.hIcon = icon;
    wcsncpy_s(data.szTip, m_tooltip.c_str(), _TRUNCATE);

    if (m_added)
    {
        Shell_NotifyIconW(NIM_MODIFY, &data);
        return;
    }
    if (Shell_NotifyIconW(NIM_ADD, &data))
    {
        // With NOTIFYICON_VERSION_4, keyboard activation and the context menu arrive as distinct events, with the
        // anchor point in wParam.
        data.uVersion = NOTIFYICON_VERSION_4;
        Shell_NotifyIconW(NIM_SETVERSION, &data);
        m_added = true;
    }
}

void TrayIcon::Notify(std::wstring_view title, std::wstring_view message)
{
    if (!m_added)
    {
        return;
    }
    NOTIFYICONDATAW data = Identity();
    data.uFlags = NIF_INFO;
    data.dwInfoFlags = NIIF_INFO | NIIF_RESPECT_QUIET_TIME;
    wcsncpy_s(data.szInfoTitle, std::wstring(title).c_str(), _TRUNCATE);
    wcsncpy_s(data.szInfo, std::wstring(message).c_str(), _TRUNCATE);
    Shell_NotifyIconW(NIM_MODIFY, &data);
}

std::optional<RECT> TrayIcon::Bounds() const
{
    NOTIFYICONIDENTIFIER identifier{ sizeof(identifier) };
    identifier.hWnd = m_window.Handle();
    identifier.uID = kIconId;
    RECT bounds{};
    if (SUCCEEDED(Shell_NotifyIconGetRect(&identifier, &bounds)) && bounds.right > bounds.left)
    {
        return bounds;
    }
    return std::nullopt;
}

NOTIFYICONDATAW TrayIcon::Identity() const noexcept
{
    NOTIFYICONDATAW data{ sizeof(data) };
    data.hWnd = m_window.Handle();
    data.uID = kIconId;
    return data;
}

void TrayIcon::Remove() noexcept
{
    if (m_added)
    {
        NOTIFYICONDATAW data = Identity();
        Shell_NotifyIconW(NIM_DELETE, &data);
        m_added = false;
    }
}
}  // namespace clippy::shell
