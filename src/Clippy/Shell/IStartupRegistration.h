#pragma once

namespace clippy::shell
{
/// Whether Clippy starts when the user signs in to Windows ("Start with Windows"), whichever way this copy of Clippy
/// was installed.
///
/// The installed and the portable app add a value under the per-user Run key (RunKeyStartup). The Store app can't:
/// its registry writes stay inside its package, so it uses the startup task its manifest declares instead
/// (PackageStartupTask). AppHost picks one at start-up; nothing else needs to know which.
///
/// UI thread only.
class IStartupRegistration
{
public:
    virtual ~IStartupRegistration() = default;

    /// True when this copy of Clippy starts at sign-in.
    [[nodiscard]] virtual bool IsEnabled() const = 0;

    /// Turns starting at sign-in on or off. Throws when Windows refuses, for example because the user switched
    /// Clippy off under Settings > Apps > Startup, where only they can switch it back on.
    virtual void SetEnabled(bool enabled) = 0;
};
}  // namespace clippy::shell
