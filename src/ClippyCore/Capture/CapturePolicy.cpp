#include "ClippyCore/Capture/CapturePolicy.h"

#include "ClippyCore/Foundation/Text.h"

#include <algorithm>

namespace clippy::capture
{
CapturePolicy::CapturePolicy() : CapturePolicy(Settings{})
{
}

CapturePolicy::CapturePolicy(const Settings& settings) : m_maxHistoryBytes(settings.maxHistoryBytes)
{
    m_excludedApps.reserve(settings.excludedApps.size());
    for (const std::wstring& app : settings.excludedApps)
    {
        m_excludedApps.push_back(text::ToLower(text::Trim(app)));
    }
}

bool CapturePolicy::AllowsSource(const ClipSource& source) const
{
    if (source.exeName.empty())
    {
        return true;
    }
    const std::wstring exe = text::ToLower(source.exeName);
    return std::ranges::find(m_excludedApps, exe) == m_excludedApps.end();
}
}  // namespace clippy::capture
