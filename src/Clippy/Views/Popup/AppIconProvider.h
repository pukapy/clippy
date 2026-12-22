#pragma once

#include "ClippyCore/Domain/IAppIconCache.h"

#include <string>
#include <unordered_map>

namespace clippy::views
{
/// App icons for the result list ("copied from Chrome" shows Chrome's icon).
///
/// The capture pipeline extracts each app's icon once and stores it as a PNG (IAppIconCache). This class turns those
/// PNGs into XAML image sources and keeps one decoded image per app, shared by every row that shows it: a history of
/// 400 clips from 6 apps decodes 6 icons, not 400.
///
/// UI thread only.
class AppIconProvider
{
public:
    /// Size in logical pixels, as shown in a result row.
    static constexpr int kIconSize = 22;

    /// Where the icons are stored; it must outlive this provider. Until it is called, Find() finds nothing.
    void Attach(IAppIconCache& icons) noexcept { m_icons = &icons; }

    /// The app's icon, or nullptr when it has not been extracted yet (the next refresh will find it).
    [[nodiscard]] winrt::Microsoft::UI::Xaml::Media::ImageSource Find(const std::wstring& exePath);

private:
    IAppIconCache* m_icons = nullptr;

    /// Decoded icons by lower-case executable path. Misses are not remembered: the capture thread may store an
    /// app's icon at any moment.
    std::unordered_map<std::wstring, winrt::Microsoft::UI::Xaml::Media::ImageSource> m_decoded;
};
}  // namespace clippy::views
