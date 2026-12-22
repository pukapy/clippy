#include "ClippyCore/Platform/AppIcon.h"

#include <shlobj.h>

#pragma comment(lib, "shell32.lib")

namespace clippy::platform
{
// SHDefExtractIcon picks the best-matching size from the executable's icon resource.
UniqueIcon ExtractAppIcon(const std::filesystem::path& executable, int sizePixels)
{
    HICON icon = nullptr;
    const HRESULT result = SHDefExtractIconW(executable.c_str(), 0, 0, &icon, nullptr, static_cast<UINT>(sizePixels));
    return SUCCEEDED(result) ? UniqueIcon(icon) : UniqueIcon();
}
}  // namespace clippy::platform
