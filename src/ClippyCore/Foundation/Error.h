#pragma once

#include <windows.h>

#include <stdexcept>
#include <string>
#include <string_view>

namespace clippy
{
/// Base class for every error Clippy raises. The message is UTF-8 and reads like
/// "Open C:\...\clippy.db: Access is denied (0x00000005)".
///
/// The core throws; boundaries (XAML event handlers, the capture thread, start-up) catch, log and degrade gracefully,
/// usually through log::Guard (Log.h).
class Error : public std::runtime_error
{
public:
    using std::runtime_error::runtime_error;
};

/// Human-readable text for a Win32 error code or HRESULT, e.g. "Access is denied (0x00000005)". Codes Windows
/// has no message for (most WIC HRESULTs, for example) come out as the hex value alone.
[[nodiscard]] std::string DescribeSystemError(DWORD code);

/// Throw clippy::Error("<operation>: <system message>"). Like ThrowIfFailed, they take the failure code first.
/// ThrowLastWin32Error reads GetLastError(), so call it straight after the API that failed.
[[noreturn]] void ThrowWin32Error(DWORD code, std::string_view operation);
[[noreturn]] void ThrowLastWin32Error(std::string_view operation);
[[noreturn]] void ThrowHResult(HRESULT result, std::string_view operation);

/// Throws clippy::Error when the HRESULT signals failure.
inline void ThrowIfFailed(HRESULT result, std::string_view operation)
{
    if (FAILED(result))
    {
        ThrowHResult(result, operation);
    }
}
}  // namespace clippy
