#pragma once

#include "ClippyCore/Platform/IInputSimulator.h"

namespace clippy::platform
{
/// IInputSimulator with SetForegroundWindow and SendInput. PasteInto runs on a thread-pool thread: it waits up to
/// 600 ms for the target to come to the front, gives it 40 ms to restore its focused control, then types.
///
/// Typing into elevated (administrator) windows is blocked by Windows; the clip then simply stays on the
/// clipboard for the user to paste.
class InputSimulator final : public IInputSimulator
{
public:
    bool Activate(HWND window) override;
    void PasteInto(HWND window) override;
};
}  // namespace clippy::platform
