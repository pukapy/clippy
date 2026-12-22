#include "ClippyCore/Platform/ShellActions.h"

#include <windows.h>
#include <shlobj.h>
#include <shellapi.h>

#include <filesystem>
#include <vector>

#pragma comment(lib, "shell32.lib")

namespace clippy::platform
{
std::filesystem::path NearestExistingFolder(const std::filesystem::path& path)
{
    std::error_code ignored;
    for (std::filesystem::path folder = path.parent_path(); !folder.empty(); folder = folder.parent_path())
    {
        if (std::filesystem::is_directory(folder, ignored))
        {
            return folder;
        }
        if (folder == folder.root_path())
        {
            break;  // the parent of a root is the root itself
        }
    }
    return {};
}

// SHOpenFolderAndSelectItems is documented to take child item IDs, but it also accepts absolute ones, which is how
// Explorer's own "Open file location" calls it; ILCreateFromPath gives absolute IDs directly.
bool ShowInFolder(std::span<const std::wstring> paths)
{
    if (paths.empty())
    {
        return false;
    }
    std::error_code ignored;
    std::vector<std::filesystem::path> existing;
    for (const std::wstring& path : paths)
    {
        if (std::filesystem::exists(path, ignored))
        {
            existing.emplace_back(path);
        }
    }
    if (existing.empty())
    {
        const std::filesystem::path folder = NearestExistingFolder(paths.front());
        return !folder.empty() && OpenWithDefaultApp(folder.wstring());
    }

    const std::filesystem::path folder = existing.front().parent_path();
    PIDLIST_ABSOLUTE folderId = ILCreateFromPathW(folder.c_str());
    if (folderId == nullptr)
    {
        return false;
    }
    std::vector<PIDLIST_ABSOLUTE> items;
    for (const std::filesystem::path& path : existing)
    {
        if (path.parent_path() == folder)
        {
            if (PIDLIST_ABSOLUTE item = ILCreateFromPathW(path.c_str()))
            {
                items.push_back(item);
            }
        }
    }
    std::vector<PCIDLIST_ABSOLUTE> selection(items.begin(), items.end());  // the API wants const item IDs
    const HRESULT result = SHOpenFolderAndSelectItems(folderId, static_cast<UINT>(selection.size()),
                                                      reinterpret_cast<PCUITEMID_CHILD_ARRAY>(selection.data()), 0);
    for (PIDLIST_ABSOLUTE item : items)
    {
        ILFree(item);
    }
    ILFree(folderId);
    return SUCCEEDED(result);
}

bool OpenWithDefaultApp(const std::wstring& target)
{
    // ShellExecute reports success as a pseudo-handle greater than 32.
    const auto result =
        reinterpret_cast<INT_PTR>(ShellExecuteW(nullptr, L"open", target.c_str(), nullptr, nullptr, SW_SHOWNORMAL));
    return result > 32;
}
}  // namespace clippy::platform
