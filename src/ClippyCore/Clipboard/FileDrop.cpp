#include "ClippyCore/Clipboard/FileDrop.h"

#include <windows.h>
#include <shlobj.h>

#include <algorithm>
#include <cstring>

namespace clippy::clipboard
{
namespace
{
/// Both parsers read entries up to the empty one (the final double NUL) or the end of the buffer, whichever
/// comes first, so a missing terminator cannot run past the payload.
std::vector<std::wstring> ParseWide(std::span<const std::uint8_t> list)
{
    // Copy into a wstring first: the list is not guaranteed to be wchar_t-aligned in the buffer.
    std::wstring buffer(list.size() / sizeof(wchar_t), L'\0');
    std::memcpy(buffer.data(), list.data(), buffer.size() * sizeof(wchar_t));

    std::vector<std::wstring> paths;
    std::size_t start = 0;
    while (start < buffer.size() && buffer[start] != L'\0')
    {
        const std::size_t end = std::min(buffer.find(L'\0', start), buffer.size());
        paths.push_back(buffer.substr(start, end - start));
        start = end + 1;
    }
    return paths;
}

/// Paths in the system ANSI code page, as very old apps still write them.
std::vector<std::wstring> ParseAnsi(std::span<const std::uint8_t> list)
{
    std::vector<std::wstring> paths;
    const auto* chars = reinterpret_cast<const char*>(list.data());
    std::size_t start = 0;
    while (start < list.size() && chars[start] != '\0')
    {
        std::size_t end = start;
        while (end < list.size() && chars[end] != '\0')
        {
            ++end;
        }
        const int length = static_cast<int>(end - start);
        std::wstring path(static_cast<std::size_t>(MultiByteToWideChar(CP_ACP, 0, chars + start, length, nullptr, 0)),
                          L'\0');
        MultiByteToWideChar(CP_ACP, 0, chars + start, length, path.data(), static_cast<int>(path.size()));
        paths.push_back(std::move(path));
        start = end + 1;
    }
    return paths;
}
}  // namespace

std::vector<std::wstring> ParseFileDrop(std::span<const std::uint8_t> dropFiles)
{
    if (dropFiles.size() < sizeof(DROPFILES))
    {
        return {};
    }
    DROPFILES header{};
    std::memcpy(&header, dropFiles.data(), sizeof(header));
    if (header.pFiles >= dropFiles.size())
    {
        return {};
    }
    const auto list = dropFiles.subspan(header.pFiles);
    return header.fWide ? ParseWide(list) : ParseAnsi(list);
}

Bytes BuildFileDrop(std::span<const std::wstring> paths)
{
    std::size_t chars = 1;  // the list ends with an extra NUL
    for (const std::wstring& path : paths)
    {
        chars += path.size() + 1;
    }

    Bytes bytes(sizeof(DROPFILES) + chars * sizeof(wchar_t), 0);
    DROPFILES header{};
    header.pFiles = sizeof(DROPFILES);
    header.fWide = TRUE;
    std::memcpy(bytes.data(), &header, sizeof(header));

    std::size_t offset = sizeof(DROPFILES);
    for (const std::wstring& path : paths)
    {
        std::memcpy(bytes.data() + offset, path.data(), path.size() * sizeof(wchar_t));
        offset += (path.size() + 1) * sizeof(wchar_t);
    }
    return bytes;
}
}  // namespace clippy::clipboard
