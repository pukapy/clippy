#pragma once

#include "Shell/MessageWindow.h"

#include "ClippyCore/Domain/Settings.h"

namespace clippy::shell
{
/// Keeps Win32 popup menus (the tray menu) in the chosen theme, following Windows when the choice is "system",
/// including after the user switches Windows' theme. Uses uxtheme's SetPreferredAppMode / FlushMenuThemes
/// (ordinals 135/136, present since Windows 10 1903); when they are missing, menus simply stay light.
class MenuThemeSync
{
public:
    /// Follows Windows' theme until Follow() says otherwise. window must outlive this object.
    explicit MenuThemeSync(MessageWindow& window);

    /// Light or dark menus from now on; Theme::System follows Windows again.
    void Follow(Theme theme);

private:
    void Apply() const;

    Theme m_theme = Theme::System;
};
}  // namespace clippy::shell
