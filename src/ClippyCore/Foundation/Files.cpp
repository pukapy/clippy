#include "ClippyCore/Foundation/Files.h"

#include "ClippyCore/Foundation/Error.h"
#include "ClippyCore/Foundation/ScopeExit.h"
#include "ClippyCore/Foundation/Text.h"

#include <fstream>
#include <iterator>
#include <limits>

namespace clippy::files
{
namespace
{
/// A path for error messages, which are UTF-8 (path::string() would use the ANSI code page, and throw for
/// characters outside it).
std::string Describe(const std::filesystem::path& file)
{
    return text::ToUtf8(file.wstring());
}
}  // namespace

Bytes ReadAll(const std::filesystem::path& file)
{
    std::ifstream stream(file, std::ios::binary);
    if (!stream)
    {
        throw Error("Cannot read " + Describe(file));
    }
    return Bytes(std::istreambuf_iterator<char>(stream), std::istreambuf_iterator<char>());
}

// The classic durable-replace sequence: write a sibling ".tmp" file, flush it to disk (FlushFileBuffers), then rename
// it over the target with MOVEFILE_WRITE_THROUGH.
void WriteAtomically(const std::filesystem::path& file, std::span<const std::uint8_t> data)
{
    if (data.size() > std::numeric_limits<DWORD>::max())
    {
        throw Error("Too large to write in one piece: " + Describe(file));
    }

    std::filesystem::path temporary = file;
    temporary += L".tmp";
    {
        const HANDLE handle =
            CreateFileW(temporary.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
        if (handle == INVALID_HANDLE_VALUE)
        {
            ThrowLastWin32Error("Create " + Describe(temporary));
        }
        const ScopeExit close([handle] { CloseHandle(handle); });

        DWORD written = 0;
        if (!WriteFile(handle, data.data(), static_cast<DWORD>(data.size()), &written, nullptr) ||
            written != data.size())
        {
            ThrowLastWin32Error("Write " + Describe(temporary));
        }
        // On disk before the rename makes it the real file; otherwise a power cut could leave an empty target.
        if (!FlushFileBuffers(handle))
        {
            ThrowLastWin32Error("Flush " + Describe(temporary));
        }
    }
    if (!MoveFileExW(temporary.c_str(), file.c_str(), MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH))
    {
        ThrowLastWin32Error("Replace " + Describe(file));
    }
}

bool MoveAside(const std::filesystem::path& file, std::wstring_view suffix) noexcept
{
    try
    {
        std::error_code error;
        if (!std::filesystem::exists(file, error))
        {
            return false;
        }
        std::filesystem::path target = file;
        target += L".";
        target += suffix;
        std::filesystem::rename(file, target, error);
        return !error;
    }
    catch (const std::exception&)
    {
        return false;  // the new name could not be built (out of memory), so nothing was moved
    }
}
}  // namespace clippy::files
