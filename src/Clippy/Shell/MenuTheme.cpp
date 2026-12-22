#include "pch.h"
#include "Shell/MenuTheme.h"

#pragma comment(lib, "advapi32.lib")

namespace clippy::shell
{
namespace
{
enum class PreferredAppMode
{
    Default,
    AllowDark,
    ForceDark,
    ForceLight,
};

using SetPreferredAppModeFunction = PreferredAppMode(WINAPI*)(PreferredAppMode);
using FlushMenuThemesFunction = void(WINAPI*)();

bool AppsUseDarkTheme()
{
    DWORD lightTheme = 1;
    DWORD size = sizeof(lightTheme);
    RegGetValueW(HKEY_CURRENT_USER, L"Software\\Microsoft\\Windows\\CurrentVersion\\Themes\\Personalize",
                 L"AppsUseLightTheme", RRF_RT_REG_DWORD, nullptr, &lightTheme, &size);
    return lightTheme == 0;
}

// uxtheme exports SetPreferredAppMode and FlushMenuThemes by ordinal only. They are loaded defensively: missing entry
// points leave menus light rather than failing.
void UseDarkMenus(bool dark)
{
    static const HMODULE uxtheme = LoadLibraryExW(L"uxtheme.dll", nullptr, LOAD_LIBRARY_SEARCH_SYSTEM32);
    if (uxtheme == nullptr)
    {
        return;
    }
    static const auto setPreferredAppMode =
        reinterpret_cast<SetPreferredAppModeFunction>(GetProcAddress(uxtheme, MAKEINTRESOURCEA(135)));
    static const auto flushMenuThemes =
        reinterpret_cast<FlushMenuThemesFunction>(GetProcAddress(uxtheme, MAKEINTRESOURCEA(136)));
    if (setPreferredAppMode != nullptr)
    {
        setPreferredAppMode(dark ? PreferredAppMode::ForceDark : PreferredAppMode::ForceLight);
    }
    if (flushMenuThemes != nullptr)
    {
        flushMenuThemes();
    }
}
}  // namespace

MenuThemeSync::MenuThemeSync(MessageWindow& window)
{
    Apply();
    window.Subscribe(WM_SETTINGCHANGE, [this](WPARAM, LPARAM lParam) -> std::optional<LRESULT> {
        const auto* setting = reinterpret_cast<const wchar_t*>(lParam);
        if (m_theme == Theme::System && setting != nullptr && wcscmp(setting, L"ImmersiveColorSet") == 0)
        {
            Apply();
        }
        return std::nullopt;  // others may care about setting changes too
    });
}

void MenuThemeSync::Follow(Theme theme)
{
    m_theme = theme;
    Apply();
}

void MenuThemeSync::Apply() const
{
    UseDarkMenus(m_theme == Theme::Dark || (m_theme == Theme::System && AppsUseDarkTheme()));
}
}  // namespace clippy::shell
