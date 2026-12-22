#pragma once

#include "ClippyCore/Security/HelloStatus.h"

#include <windows.h>

#include <functional>
#include <string>

/// Windows Hello (the PIN, face or fingerprint the user signs in with), through Windows.Security.Credentials.UI's
/// UserConsentVerifier: whether it can confirm the user, and the prompt that does. Like WindowsTextRecognizer, this
/// lives in the app rather than the core because it needs WinRT.
///
/// Both calls return at once and report later, once, on the calling thread, which must be a UI thread with a
/// DispatcherQueue. Neither throws: an unexpected error is logged and reported as HelloStatus::Failed.
namespace clippy::adapters::windows_hello
{
using Callback = std::function<void(security::HelloStatus)>;

/// Reports Ok when Windows Hello is ready to confirm this user, otherwise why it isn't.
void CheckAvailability(Callback done);

/// Shows Windows Hello's prompt with reason as its message, and reports how it ended. owner is the window the
/// prompt belongs to: Windows keeps the prompt in front of it, and gives the focus back to it afterwards.
void Verify(HWND owner, std::wstring reason, Callback done);
}  // namespace clippy::adapters::windows_hello
