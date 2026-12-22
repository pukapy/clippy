#pragma once

#include <windows.h>

namespace clippy::platform
{
/// Port for acting on other apps' windows on the user's behalf: bringing one to the front and typing Ctrl+V.
///
/// PasteService depends on this interface. InputSimulator implements it with SendInput; the tests use
/// FakeInputSimulator, so no test ever types into the user's apps.
class IInputSimulator
{
public:
    virtual ~IInputSimulator() = default;

    /// Brings window to the front, restoring it if minimized. Windows only allows this while Clippy is the
    /// foreground app, so call it before the popup hides. Returns false when window no longer exists or
    /// Windows refused.
    virtual bool Activate(HWND window) = 0;

    /// Types Ctrl+V into window once it has the foreground. Returns at once: the wait and the keystrokes happen
    /// in the background. Gives up silently if window does not come to the front soon; the clip then simply
    /// stays on the clipboard. Modifier keys the user still holds are released first, so Shift+Enter in the
    /// popup cannot turn into Ctrl+Shift+V.
    virtual void PasteInto(HWND window) = 0;
};
}  // namespace clippy::platform
