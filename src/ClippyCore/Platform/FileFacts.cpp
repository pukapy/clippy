#include "ClippyCore/Platform/FileFacts.h"

#include <windows.h>
#include <commctrl.h>  // before commoncontrols.h, which uses its types
#include <commoncontrols.h>
#include <shellapi.h>

#include <filesystem>

#pragma comment(lib, "shell32.lib")

namespace clippy::platform
{
namespace
{
// Icons come from the shell's "extra large" (48x48) system image list, so they stay sharp when shown at 32 logical
// pixels on a display scaled to 150 %. For a file that is gone, SHGFI_USEFILEATTRIBUTES asks for the icon of its type
// without touching the disk.
UniqueIcon ShellIcon(const std::wstring& path, bool exists, bool isFolder)
{
    SHFILEINFOW info{};
    const DWORD attributes = isFolder ? FILE_ATTRIBUTE_DIRECTORY : FILE_ATTRIBUTE_NORMAL;
    const UINT flags = SHGFI_SYSICONINDEX | (exists ? 0u : SHGFI_USEFILEATTRIBUTES);
    if (SHGetFileInfoW(path.c_str(), attributes, &info, sizeof(info), flags) == 0)
    {
        return UniqueIcon();
    }
    IImageList* images = nullptr;
    if (FAILED(SHGetImageList(SHIL_EXTRALARGE, IID_PPV_ARGS(&images))))
    {
        return UniqueIcon();
    }
    HICON icon = nullptr;
    images->GetIcon(info.iIcon, ILD_TRANSPARENT, &icon);
    images->Release();
    return UniqueIcon(icon);
}
}  // namespace

FileFacts InspectFile(const std::wstring& path)
{
    FileFacts facts;
    std::error_code error;
    const std::filesystem::file_status status = std::filesystem::status(path, error);
    facts.exists = !error && std::filesystem::exists(status);
    facts.isFolder =
        facts.exists ? std::filesystem::is_directory(status) : !std::filesystem::path(path).has_extension();
    if (facts.exists && !facts.isFolder)
    {
        const std::uintmax_t size = std::filesystem::file_size(path, error);
        facts.sizeBytes = error ? 0 : static_cast<std::int64_t>(size);
    }
    facts.icon = ShellIcon(path, facts.exists, facts.isFolder);
    return facts;
}
}  // namespace clippy::platform
