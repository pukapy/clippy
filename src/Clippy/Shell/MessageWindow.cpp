#include "pch.h"
#include "Shell/MessageWindow.h"

namespace clippy::shell
{
MessageWindow::MessageWindow(const wchar_t* title)
{
    const HINSTANCE instance = GetModuleHandleW(nullptr);
    WNDCLASSEXW windowClass{ sizeof(windowClass) };
    windowClass.lpfnWndProc = &MessageWindow::WindowProc;
    windowClass.hInstance = instance;
    windowClass.lpszClassName = kClassName;
    RegisterClassExW(&windowClass);

    m_window =
        CreateWindowExW(WS_EX_TOOLWINDOW, kClassName, title, WS_POPUP, 0, 0, 0, 0, nullptr, nullptr, instance, this);
    if (m_window == nullptr)
    {
        ThrowLastWin32Error("Create the message window");
    }
    // A second instance may run at a different integrity level; let its request through.
    ChangeWindowMessageFilterEx(m_window, kShowPopupMessage, MSGFLT_ALLOW, nullptr);
}

MessageWindow::~MessageWindow()
{
    m_handlers.clear();
    DestroyWindow(m_window);
}

void MessageWindow::Subscribe(UINT message, Handler handler)
{
    m_handlers.emplace(message, std::move(handler));
}

LRESULT CALLBACK MessageWindow::WindowProc(HWND window, UINT message, WPARAM wParam, LPARAM lParam)
{
    if (message == WM_NCCREATE)
    {
        const auto* creation = reinterpret_cast<const CREATESTRUCTW*>(lParam);
        SetWindowLongPtrW(window, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(creation->lpCreateParams));
    }
    auto* self = reinterpret_cast<MessageWindow*>(GetWindowLongPtrW(window, GWLP_USERDATA));
    return self != nullptr ? self->Dispatch(window, message, wParam, lParam)
                           : DefWindowProcW(window, message, wParam, lParam);
}

LRESULT MessageWindow::Dispatch(HWND window, UINT message, WPARAM wParam, LPARAM lParam)
{
    const auto [first, last] = m_handlers.equal_range(message);
    for (auto handler = first; handler != last; ++handler)
    {
        if (const std::optional<LRESULT> result = handler->second(wParam, lParam))
        {
            return *result;
        }
    }
    return DefWindowProcW(window, message, wParam, lParam);
}
}  // namespace clippy::shell
