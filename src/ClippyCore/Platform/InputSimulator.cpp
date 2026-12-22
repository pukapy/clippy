#include "ClippyCore/Platform/InputSimulator.h"

#include "ClippyCore/Foundation/Log.h"

#include <array>
#include <chrono>
#include <iterator>

namespace clippy::platform
{
namespace
{
/// How long the target may take to come to the foreground. Slow apps get time, but a late Ctrl+V must not land
/// elsewhere.
constexpr std::chrono::milliseconds kForegroundTimeout{ 600 };
constexpr std::chrono::milliseconds kPollInterval{ 10 };

/// Lets the target restore its focused control before the keystrokes arrive.
constexpr std::chrono::milliseconds kSettleDelay{ 40 };

constexpr WORD kModifierKeys[] = {
    VK_LSHIFT, VK_RSHIFT, VK_LCONTROL, VK_RCONTROL, VK_LMENU, VK_RMENU, VK_LWIN, VK_RWIN
};

INPUT KeyEvent(WORD key, bool release) noexcept
{
    INPUT input{};
    input.type = INPUT_KEYBOARD;
    input.ki.wVk = key;
    input.ki.dwFlags = release ? KEYEVENTF_KEYUP : 0;
    // Right Ctrl, right Alt and the Windows keys are extended keys; without the flag a synthesized release
    // may not match the key the user is holding, which then stays stuck.
    if (key == VK_RCONTROL || key == VK_RMENU || key == VK_LWIN || key == VK_RWIN)
    {
        input.ki.dwFlags |= KEYEVENTF_EXTENDEDKEY;
    }
    return input;
}

bool IsHeld(int key) noexcept
{
    return (GetAsyncKeyState(key) & 0x8000) != 0;
}

bool WaitForForeground(HWND window) noexcept
{
    const auto deadline = std::chrono::steady_clock::now() + kForegroundTimeout;
    while (GetForegroundWindow() != window)
    {
        if (std::chrono::steady_clock::now() >= deadline)
        {
            return false;
        }
        Sleep(static_cast<DWORD>(kPollInterval.count()));
    }
    return true;
}

/// Releases modifiers the user may still be holding (e.g. Shift from Shift+Enter), then types Ctrl+V. The keystrokes
/// fit a fixed buffer, so nothing is allocated: at most a Ctrl tap, one release per modifier and the four of Ctrl+V.
void TypeControlV() noexcept
{
    std::array<INPUT, 2 + std::size(kModifierKeys) + 4> inputs{};
    UINT count = 0;
    const auto add = [&](WORD key, bool release) noexcept { inputs[count++] = KeyEvent(key, release); };
    if (IsHeld(VK_LMENU) || IsHeld(VK_RMENU))
    {
        // Tap Ctrl first so releasing Alt does not open the target's menu bar.
        add(VK_CONTROL, false);
        add(VK_CONTROL, true);
    }
    for (const WORD key : kModifierKeys)
    {
        if (IsHeld(key))
        {
            add(key, true);
        }
    }
    add(VK_CONTROL, false);
    add('V', false);
    add('V', true);
    add(VK_CONTROL, true);
    SendInput(count, inputs.data(), sizeof(INPUT));
}

/// Thread-pool callback: wait for the target window, which is the context, then type.
void CALLBACK RunPasteJob(PTP_CALLBACK_INSTANCE, void* context) noexcept
{
    const auto target = static_cast<HWND>(context);
    if (!WaitForForeground(target))
    {
        log::Warning(L"The target window did not come to the front; the clip is left on the clipboard");
        return;
    }
    Sleep(static_cast<DWORD>(kSettleDelay.count()));
    TypeControlV();
}
}  // namespace

bool InputSimulator::Activate(HWND window)
{
    if (window == nullptr || !IsWindow(window))
    {
        return false;
    }
    if (IsIconic(window))
    {
        ShowWindow(window, SW_RESTORE);
    }
    return SetForegroundWindow(window) != FALSE;
}

// The keystrokes are typed from a thread-pool callback: waiting for the target window must not block the UI. The
// window handle itself is the callback's context, so nothing is allocated or handed over.
void InputSimulator::PasteInto(HWND window)
{
    if (!TrySubmitThreadpoolCallback(&RunPasteJob, window, nullptr))
    {
        log::Warning(L"The paste could not be scheduled; the clip is left on the clipboard");
    }
}
}  // namespace clippy::platform
