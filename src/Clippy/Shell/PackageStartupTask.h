#pragma once

#include "Shell/IStartupRegistration.h"

#include <string>

namespace clippy::shell
{
/// "Start with Windows" for the Store app: the startup task (Windows.ApplicationModel.StartupTask) declared in
/// Package.appxmanifest. Only usable with package identity.
///
/// Windows keeps the task's state, and the user can also switch it under Settings > Apps > Startup; this class reads
/// that back.
class PackageStartupTask final : public IStartupRegistration
{
public:
    /// @param taskId  The TaskId of the startup task extension in Package.appxmanifest.
    explicit PackageStartupTask(std::wstring taskId);

    /// True when the task is enabled, by the user or by a policy.
    [[nodiscard]] bool IsEnabled() const override;

    /// Enables or disables the task. Throws clippy::Error when Windows keeps it off: the user or a policy
    /// disabled it under Settings > Apps > Startup, and only they can enable it again.
    void SetEnabled(bool enabled) override;

private:
    std::wstring m_taskId;
};
}  // namespace clippy::shell
