#pragma once

#include "Shell/IStartupRegistration.h"

#include <optional>
#include <string>

namespace clippy::shell
{
/// "Start with Windows" for the installed and the portable app: a value under
/// HKCU\Software\Microsoft\Windows\CurrentVersion\Run that starts Clippy at sign-in. The key is per user, so no
/// administrator rights are needed. The installer writes the same value, under the same name.
class RunKeyStartup final : public IStartupRegistration
{
public:
    /// @param valueName  Name of the Run value.
    /// @param command    The full command line Windows runs at sign-in.
    RunKeyStartup(std::wstring valueName, std::wstring command);

    /// True when the Run value starts this copy of Clippy (holds exactly command, ignoring case). A value left by
    /// a copy elsewhere, an older build say, counts as off: switching it on then points sign-in at this copy.
    [[nodiscard]] bool IsEnabled() const override;

    /// Writes the value (replacing a command that starts another copy) or deletes it.
    /// Throws clippy::Error when the registry refuses.
    void SetEnabled(bool enabled) override;

private:
    /// The command the Run value holds now, or nullopt when there is none.
    [[nodiscard]] std::optional<std::wstring> StoredCommand() const;

    std::wstring m_valueName;
    std::wstring m_command;
};
}  // namespace clippy::shell
