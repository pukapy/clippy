#pragma once

#include <filesystem>
#include <span>
#include <string>

namespace clippy::platform
{
/// The deepest folder above path that still exists: "D:\Old" for "D:\Old\Gone\file.txt" once "Gone" was deleted.
/// Empty when not even the root exists (a disconnected drive or share). ShowInFolder() opens it for moved files.
[[nodiscard]] std::filesystem::path NearestExistingFolder(const std::filesystem::path& path);

/// Opens an Explorer window on the folder of the first path that still exists, with every given item of that
/// folder selected. When none exists any more, opens the nearest folder above the first one that still does:
/// the closest Clippy can get to where a moved file was. Returns false when there is nothing to show (the whole
/// drive is gone). Call it on a thread with COM initialized (the UI thread has it).
bool ShowInFolder(std::span<const std::wstring> paths);

/// Opens a file, folder or web address with its default app, as double-clicking it would. Returns false when
/// Windows refuses: the item is gone, or no app handles it.
bool OpenWithDefaultApp(const std::wstring& target);
}  // namespace clippy::platform
