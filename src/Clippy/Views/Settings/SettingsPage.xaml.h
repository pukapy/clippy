#pragma once

#include "SettingsPage.g.h"

#include "Views/Settings/ISettingsHost.h"

#include "ClippyCore/Domain/Settings.h"
#include "ClippyCore/Security/HelloStatus.h"

#include <chrono>
#include <functional>
#include <optional>
#include <vector>

namespace winrt::Clippy::implementation
{
/// The settings page shown inside the popup: recording, lock, shortcut and look, storage, about.
///
/// Every control applies its change at once through ISettingsHost, so there is nothing to save or cancel; only the
/// lock switch first has Windows Hello confirm the user. What the page offers (shortcuts, size limits, grace periods)
/// and how it names it comes from presentation/SettingsChoices and presentation/LockMessages, which are tested.
///
/// UI thread only.
struct SettingsPage : SettingsPageT<SettingsPage>
{
    SettingsPage() = default;

    /// Runs after the XAML is loaded (C++/WinRT calls it right after construction).
    void InitializeComponent();

    /// Where settings come from and go to; host must outlive the page. clearHistory asks the popup to confirm and
    /// clear the history. Call once, before the first Load().
    void Attach(clippy::views::ISettingsHost& host, std::function<void()> clearHistory);

    /// Fills every control from the current settings. Called each time the page is shown.
    void Load();

    // XAML event handlers
    void OnPauseToggled(const Windows::Foundation::IInspectable&, const Microsoft::UI::Xaml::RoutedEventArgs&);
    void OnRecognizeToggled(const Windows::Foundation::IInspectable&, const Microsoft::UI::Xaml::RoutedEventArgs&);
    void OnStartupToggled(const Windows::Foundation::IInspectable&, const Microsoft::UI::Xaml::RoutedEventArgs&);
    void OnShortcutChanged(const Windows::Foundation::IInspectable&,
                           const Microsoft::UI::Xaml::Controls::SelectionChangedEventArgs&);
    void OnThemeChanged(const Windows::Foundation::IInspectable&,
                        const Microsoft::UI::Xaml::Controls::SelectionChangedEventArgs&);
    void OnLimitChanged(const Windows::Foundation::IInspectable&,
                        const Microsoft::UI::Xaml::Controls::SelectionChangedEventArgs&);
    void OnLockToggled(const Windows::Foundation::IInspectable&, const Microsoft::UI::Xaml::RoutedEventArgs&);
    void OnLockGraceChanged(const Windows::Foundation::IInspectable&,
                            const Microsoft::UI::Xaml::Controls::SelectionChangedEventArgs&);
    void OnSignInOptionsClicked(const Windows::Foundation::IInspectable&, const Microsoft::UI::Xaml::RoutedEventArgs&);
    void OnAddExcludedClicked(const Windows::Foundation::IInspectable&, const Microsoft::UI::Xaml::RoutedEventArgs&);
    void OnExcludeBoxKeyDown(const Windows::Foundation::IInspectable&,
                             const Microsoft::UI::Xaml::Input::KeyRoutedEventArgs& args);
    void OnOpenFolderClicked(const Windows::Foundation::IInspectable&, const Microsoft::UI::Xaml::RoutedEventArgs&);
    void OnClearClicked(const Windows::Foundation::IInspectable&, const Microsoft::UI::Xaml::RoutedEventArgs&);
    void OnSupportClicked(const Windows::Foundation::IInspectable&, const Microsoft::UI::Xaml::RoutedEventArgs&);

private:
    /// Reads the current settings, lets change modify them and applies the result; returns what ApplySettings()
    /// returned. Does nothing while Load() fills the controls, whose change events fire then too.
    clippy::views::ApplySettingsResult Change(const std::function<void(clippy::Settings&)>& change);

    void ShowShortcuts(const clippy::Hotkey& current);
    void ShowLimits(std::int64_t current);
    void ShowLockGracePeriods(std::chrono::minutes current);
    void ShowExcludedApps(const std::vector<std::wstring>& apps);

    /// Asks the host whether Windows Hello is ready, then updates the lock's controls.
    void CheckWindowsHello();

    /// The lock switch, the grace period and their explanation, for the current settings, what Windows Hello last
    /// said and whether its prompt is up.
    void ShowLockState();

    /// Windows Hello answered the prompt the lock switch opened: applies the change, or puts the switch back.
    void OnLockConfirmed(bool turnOn, clippy::security::HelloStatus status);
    void ShowUsage();
    void AddExcludedApp();
    void RemoveExcludedApp(const std::wstring& app);

    clippy::views::ISettingsHost* m_host = nullptr;
    std::function<void()> m_clearHistory;

    /// What each ShortcutBox item stands for, in order.
    std::vector<clippy::Hotkey> m_hotkeys;

    /// What each LimitBox item stands for, in order.
    std::vector<std::int64_t> m_limits;

    /// What each LockGraceBox item stands for, in order.
    std::vector<std::chrono::minutes> m_gracePeriods;

    /// Windows Hello's answer to the last availability check; unknown until it comes.
    std::optional<clippy::security::HelloStatus> m_hello;

    /// The lock switch's Windows Hello prompt is up.
    bool m_confirming = false;

    /// Set while Load() fills the controls.
    bool m_loading = false;
};
}  // namespace winrt::Clippy::implementation

namespace winrt::Clippy::factory_implementation
{
struct SettingsPage : SettingsPageT<SettingsPage, implementation::SettingsPage>
{
};
}  // namespace winrt::Clippy::factory_implementation
