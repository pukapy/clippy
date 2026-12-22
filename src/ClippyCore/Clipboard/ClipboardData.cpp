#include "ClippyCore/Clipboard/ClipboardData.h"

#include <cstring>

namespace clippy::clipboard
{
ClipboardData UnicodeText(std::wstring_view text)
{
    Bytes bytes((text.size() + 1) * sizeof(wchar_t), 0);
    std::memcpy(bytes.data(), text.data(), text.size() * sizeof(wchar_t));
    return { CF_UNICODETEXT, std::move(bytes) };
}

ClipboardData DwordValue(UINT format, DWORD value)
{
    Bytes bytes(sizeof(value));
    std::memcpy(bytes.data(), &value, sizeof(value));
    return { format, std::move(bytes) };
}
}  // namespace clippy::clipboard
