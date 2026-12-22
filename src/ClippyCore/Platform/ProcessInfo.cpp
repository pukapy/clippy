#include "ClippyCore/Platform/ProcessInfo.h"

#include "ClippyCore/Foundation/Text.h"

#include <format>
#include <vector>

#pragma comment(lib, "version.lib")

namespace clippy::platform
{
// PROCESS_QUERY_LIMITED_INFORMATION is enough for the image path and works for most processes; elevated ones may
// still refuse, which simply leaves the source unknown.
std::wstring QueryProcessImagePath(DWORD processId)
{
    HANDLE process = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, processId);
    if (process == nullptr)
    {
        return {};
    }
    wchar_t path[MAX_PATH * 2] = {};
    DWORD length = MAX_PATH * 2;
    const BOOL found = QueryFullProcessImageNameW(process, 0, path, &length);
    CloseHandle(process);
    return found ? std::wstring(path, length) : std::wstring();
}

std::wstring QueryFileDescription(const std::filesystem::path& executable)
{
    DWORD ignored = 0;
    const DWORD size = GetFileVersionInfoSizeW(executable.c_str(), &ignored);
    if (size == 0)
    {
        return {};
    }
    std::vector<std::uint8_t> versionInfo(size);
    if (!GetFileVersionInfoW(executable.c_str(), 0, size, versionInfo.data()))
    {
        return {};
    }

    struct LanguageAndCodePage
    {
        WORD language;
        WORD codePage;
    };
    LanguageAndCodePage* translations = nullptr;
    UINT translationsSize = 0;
    if (!VerQueryValueW(versionInfo.data(), L"\\VarFileInfo\\Translation", reinterpret_cast<void**>(&translations),
                        &translationsSize) ||
        translationsSize < sizeof(LanguageAndCodePage))
    {
        return {};
    }

    const std::wstring query = std::format(L"\\StringFileInfo\\{:04x}{:04x}\\FileDescription", translations[0].language,
                                           translations[0].codePage);
    wchar_t* description = nullptr;
    UINT descriptionLength = 0;
    if (!VerQueryValueW(versionInfo.data(), query.c_str(), reinterpret_cast<void**>(&description),
                        &descriptionLength) ||
        description == nullptr)
    {
        return {};
    }
    return text::Trim(description);
}
}  // namespace clippy::platform
