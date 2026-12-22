#pragma once

#include <filesystem>
#include <optional>

namespace clippy
{
/// Locations of Clippy's files. Only Resolve() and the constructor touch the disk; the accessors build paths.
///
/// The data directory is %LOCALAPPDATA%\Clippy by default: the local (non-roaming) profile, so the history never
/// syncs anywhere. %CLIPPY_DATA_DIR% overrides it, which tests and tooling use to work on a scratch history.
class AppPaths
{
public:
    /// %CLIPPY_DATA_DIR% when set, otherwise %LOCALAPPDATA%\Clippy; created if needed. Throws clippy::Error when
    /// %LOCALAPPDATA% cannot be located, std::filesystem::filesystem_error when the directory cannot be created.
    [[nodiscard]] static AppPaths Resolve();

    /// %CLIPPY_DATA_DIR% when it is set to a usable path: the scratch history that tests and tooling work on.
    /// Reads the environment only.
    [[nodiscard]] static std::optional<std::filesystem::path> ScratchRoot();

    /// Uses root as the data directory, creating it if needed (tests point it at a temporary directory).
    explicit AppPaths(std::filesystem::path root);

    /// The data directory, and the files in it: the encrypted history (SQLite keeps "-wal" and "-shm" files next
    /// to it), the DPAPI-wrapped key and the diagnostic log.
    [[nodiscard]] const std::filesystem::path& Root() const noexcept { return m_root; }
    [[nodiscard]] std::filesystem::path DatabaseFile() const { return m_root / L"clippy.db"; }
    [[nodiscard]] std::filesystem::path KeyFile() const { return m_root / L"key.dpapi"; }
    [[nodiscard]] std::filesystem::path LogFile() const { return m_root / L"clippy.log"; }

private:
    std::filesystem::path m_root;
};
}  // namespace clippy
