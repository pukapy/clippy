#include "ClippyCore/Foundation/Error.h"

#include "ClippyCore/Foundation/Text.h"

#include <cwctype>
#include <format>

namespace clippy
{
// The message comes from FormatMessage, trimmed of the trailing period and line break Windows adds.
std::string DescribeSystemError(DWORD code)
{
    wchar_t* buffer = nullptr;
    const DWORD flags = FORMAT_MESSAGE_ALLOCATE_BUFFER | FORMAT_MESSAGE_FROM_SYSTEM | FORMAT_MESSAGE_IGNORE_INSERTS;
    const DWORD length = FormatMessageW(flags, nullptr, code, 0, reinterpret_cast<wchar_t*>(&buffer), 0, nullptr);

    std::wstring message = (length != 0 && buffer != nullptr) ? std::wstring(buffer, length) : std::wstring();
    LocalFree(buffer);
    while (!message.empty() && (std::iswspace(message.back()) || message.back() == L'.'))
    {
        message.pop_back();
    }

    const std::string hex = std::format("0x{:08X}", code);
    return message.empty() ? hex : std::format("{} ({})", text::ToUtf8(message), hex);
}

void ThrowWin32Error(DWORD code, std::string_view operation)
{
    throw Error(std::format("{}: {}", operation, DescribeSystemError(code)));
}

void ThrowLastWin32Error(std::string_view operation)
{
    ThrowWin32Error(GetLastError(), operation);
}

void ThrowHResult(HRESULT result, std::string_view operation)
{
    throw Error(std::format("{}: {}", operation, DescribeSystemError(static_cast<DWORD>(result))));
}
}  // namespace clippy
