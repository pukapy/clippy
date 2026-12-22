#include "pch.h"
#include "Shell/SingleInstance.h"

#include "Shell/MessageWindow.h"

namespace clippy::shell
{
SingleInstance::SingleInstance(const wchar_t* mutexName)
    : m_mutex(CreateMutexW(nullptr, TRUE, mutexName)),
      m_first(m_mutex != nullptr && GetLastError() != ERROR_ALREADY_EXISTS)
{
}

SingleInstance::~SingleInstance()
{
    if (m_mutex != nullptr)
    {
        CloseHandle(m_mutex);
    }
}

void SingleInstance::ShowRunningInstance(const wchar_t* windowTitle)
{
    const HWND running = FindWindowW(MessageWindow::kClassName, windowTitle);
    if (running == nullptr)
    {
        return;
    }
    DWORD processId = 0;
    GetWindowThreadProcessId(running, &processId);
    AllowSetForegroundWindow(processId);  // this process was just started by the user, so it may grant this
    PostMessageW(running, MessageWindow::kShowPopupMessage, 0, 0);
}
}  // namespace clippy::shell
