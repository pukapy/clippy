#include "ClippyCore/Foundation/AppPaths.h"

#include "ClippyCore/Foundation/Error.h"

#include <shlobj.h>

#pragma comment(lib, "shell32.lib")
#pragma comment(lib, "ole32.lib")

namespace clippy
{
namespace
{
constexpr wchar_t kOverrideVariable[] = L"CLIPPY_DATA_DIR";

std::filesystem::path DefaultRoot()
{
    // The Store app's writes to %LOCALAPPDATA% land in a folder of its package. Asking for that real
    // location keeps the path Clippy shows, and opens in Explorer, true; for any other app it changes nothing.
    PWSTR localAppData = nullptr;
    const HRESULT result = SHGetKnownFolderPath(
        FOLDERID_LocalAppData, KF_FLAG_CREATE | KF_FLAG_RETURN_FILTER_REDIRECTION_TARGET, nullptr, &localAppData);
    const std::filesystem::path root =
        SUCCEEDED(result) ? std::filesystem::path(localAppData) / L"Clippy" : std::filesystem::path();
    CoTaskMemFree(localAppData);
    ThrowIfFailed(result, "Locate %LOCALAPPDATA%");
    return root;
}
}  // namespace

AppPaths AppPaths::Resolve()
{
    if (std::optional<std::filesystem::path> scratch = ScratchRoot())
    {
        return AppPaths(std::move(*scratch));
    }
    return AppPaths(DefaultRoot());
}

std::optional<std::filesystem::path> AppPaths::ScratchRoot()
{
    wchar_t custom[MAX_PATH * 2] = {};
    const DWORD length = GetEnvironmentVariableW(kOverrideVariable, custom, MAX_PATH * 2);
    // 0: not set. A length that does not fit the buffer is not a usable path either.
    if (length == 0 || length >= MAX_PATH * 2)
    {
        return std::nullopt;
    }
    return std::filesystem::path(custom);
}

AppPaths::AppPaths(std::filesystem::path root) : m_root(std::move(root))
{
    std::filesystem::create_directories(m_root);
}
}  // namespace clippy
