#pragma once

#include <filesystem>
#include <string>

namespace clippy
{
/// Which Clippy a process is within the user's session, and how later launches find it. The installed app runs once
/// per session. A UI test instance (CLIPPY_UI_REVIEW) runs once per scratch data folder, beside the installed app, so
/// its single-instance mutex and the title of its message window are keyed by that folder.
struct InstanceIdentity
{
    /// The single-instance mutex, in the session namespace.
    std::wstring mutexName;

    /// The title of the hidden message window. A later launch hands over to the window of exactly this title.
    std::wstring windowTitle;

    /// A UI test instance rather than the installed app.
    bool test = false;
};

/// The installed app. It never changes, so every version of Clippy finds every other one, and the installer finds
/// whichever is running.
[[nodiscard]] InstanceIdentity InstalledInstance();

/// A UI test instance working on dataFolder. Every spelling of the same folder (letter case, separators, a trailing
/// separator, a relative path) gives the same identity; different folders give different ones.
[[nodiscard]] InstanceIdentity TestInstance(const std::filesystem::path& dataFolder);
}  // namespace clippy
