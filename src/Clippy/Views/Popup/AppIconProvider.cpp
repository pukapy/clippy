#include "pch.h"
#include "Views/Popup/AppIconProvider.h"

#include "Views/BitmapLoader.h"

#include "ClippyCore/Foundation/Log.h"
#include "ClippyCore/Foundation/Text.h"

namespace clippy::views
{
winrt::Microsoft::UI::Xaml::Media::ImageSource AppIconProvider::Find(const std::wstring& exePath)
{
    if (m_icons == nullptr || exePath.empty())
    {
        return nullptr;
    }

    const std::wstring key = text::ToLower(exePath);
    if (const auto decoded = m_decoded.find(key); decoded != m_decoded.end())
    {
        return decoded->second;
    }

    std::optional<Bytes> png =
        log::Try(L"Load an app icon", [&] { return m_icons->Load(exePath); }).value_or(std::nullopt);
    if (!png)
    {
        return nullptr;  // not cached as "missing": the capture thread may store it any moment
    }
    auto icon = CreateBitmap(std::move(*png), kIconSize);
    m_decoded.emplace(key, icon);
    return icon;
}
}  // namespace clippy::views
