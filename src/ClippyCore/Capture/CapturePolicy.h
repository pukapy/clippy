#pragma once

#include "ClippyCore/Domain/Clip.h"
#include "ClippyCore/Domain/Settings.h"

namespace clippy::capture
{
/// Rules for what Clippy records: which apps are never recorded (password managers by default) and how large the
/// history may grow.
///
/// Built from Settings; the capture service applies a fresh policy whenever the settings change.
class CapturePolicy
{
public:
    /// The policy of default Settings.
    CapturePolicy();
    explicit CapturePolicy(const Settings& settings);

    /// False for clips copied in an excluded app (matched by executable name, ignoring case). A clip whose
    /// source is unknown is allowed: losing a copy would be worse than keeping one Windows could not attribute.
    [[nodiscard]] bool AllowsSource(const ClipSource& source) const;

    /// Size limit of the whole history, in bytes; beyond it the oldest unpinned clips are deleted.
    [[nodiscard]] std::int64_t MaxHistoryBytes() const noexcept { return m_maxHistoryBytes; }

private:
    /// Lower-case executable names.
    std::vector<std::wstring> m_excludedApps;

    std::int64_t m_maxHistoryBytes = kDefaultMaxHistoryBytes;
};
}  // namespace clippy::capture
