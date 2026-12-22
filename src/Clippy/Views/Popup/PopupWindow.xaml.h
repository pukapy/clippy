#pragma once

#include "PopupWindow.g.h"

#include "Views/Popup/AppIconProvider.h"
#include "Views/Popup/ClipItem.h"
#include "Views/Preview/ClipPreview.xaml.h"
#include "Views/Popup/ClipSearch.h"
#include "Views/Popup/IPopupHost.h"
#include "Views/Settings/ISettingsHost.h"
#include "Views/Settings/SettingsPage.xaml.h"

#include "ClippyCore/Domain/IAppIconCache.h"
#include "ClippyCore/Domain/IClipRepository.h"
#include "ClippyCore/Presentation/PopupPlacement.h"
#include "ClippyCore/Security/HelloStatus.h"

#include <optional>

namespace winrt::Clippy::implementation
{
/// What the popup needs from the rest of the application. XAML creates the window through a parameterless
/// constructor, so these are handed over once, right after creation, through Attach().
struct PopupServices
{
    clippy::IClipRepository& clips;
    clippy::IAppIconCache& icons;
    clippy::views::IPopupHost& host;
    clippy::views::ISettingsHost& settings;
};

/// The page that fills the popup.
enum class PopupView
{
    /// The search box, the results and the preview.
    Search,

    /// The settings page.
    Settings,

    /// The lock screen: Clippy's lock is on and nobody has unlocked it yet, so nothing of the history shows.
    Locked,
};

/// The search popup: a borderless, always-on-top acrylic window that lists the history, previews the selection and
/// pastes what the user picks. Created once at start-up, then only shown and hidden, so it opens instantly.
///
/// The window itself handles:
/// - window chrome, placement (next to the tray, or centered like a launcher) and theme;
/// - keyboard and mouse input: search, navigate, filter, paste, copy, open, pin, delete;
/// - showing results: rows (ClipItem), the empty state, and a footer with hints for the selected clip;
/// - switching between the search, the settings page and the lock screen.
///
/// It delegates searching to ClipSearch (debounced, off the UI thread), the preview pane to ClipPreview, the settings
/// to SettingsPage, app icons to AppIconProvider, and everything application-wide to IPopupHost (paste, copy, unlock,
/// quit) and ISettingsHost (settings).
///
/// UI thread only.
struct PopupWindow : PopupWindowT<PopupWindow>
{
    PopupWindow() = default;

    /// Runs after the XAML is loaded (C++/WinRT calls it right after construction).
    void InitializeComponent();

    /// Hands over the services. Call once, right after creation and before ShowAt(); they must stay alive until
    /// Shutdown() has returned.
    void Attach(PopupServices services);

    // Driven by AppHost

    /// Resets the search, positions the window for the anchor and brings it to the front. locked (AppHost decides,
    /// with security::AppLock) shows the lock screen instead and asks Windows Hello right away; the history isn't
    /// even loaded until the user gets through.
    void ShowAt(clippy::presentation::PopupAnchor anchor, POINT anchorPoint, bool locked);

    /// Hides the window, ready to be shown again, and cancels any pending search.
    void Hide();

    /// Another app came to the foreground at tick (GetTickCount): the user clicked or switched elsewhere, so the
    /// popup gets out of the way, as it does when it loses activation. This also covers a popup that Windows
    /// didn't give the foreground, which therefore can't lose it. A switch from before the popup was shown is
    /// ignored: the notification is queued, so the tray click that opened the popup can arrive after it.
    void OnOtherAppActivated(DWORD tick);

    [[nodiscard]] bool IsShown() const noexcept { return m_shown; }

    /// Whether the lock screen is up.
    [[nodiscard]] bool IsLocked() const noexcept { return m_view == PopupView::Locked; }

    /// The window's handle, for Windows Hello's prompt to belong to.
    [[nodiscard]] HWND WindowHandle();

    /// Whether a Windows Hello prompt that AppHost showed over the popup is still up.
    [[nodiscard]] bool IsPrompting() const noexcept { return m_prompting; }

    /// AppHost shows a Windows Hello prompt over the popup (true), or the prompt closed (false). The prompt takes the
    /// foreground, which must not close the popup, and switching to and from it isn't the user moving on.
    void SetPrompting(bool prompting);

    /// Time since the last Hide(). Tells a tray click that has just hidden the popup apart from a new one.
    [[nodiscard]] std::chrono::steady_clock::duration TimeSinceHidden() const noexcept
    {
        return std::chrono::steady_clock::now() - m_hiddenAt;
    }

    /// The history changed: re-run the current search, keeping the selection.
    void Refresh();

    /// Clip count and the "Paused" badge in the footer.
    void UpdateStatus();

    /// Asks in a dialog, then deletes every unpinned clip. The dialog lives in the popup: call it while shown. On the
    /// lock screen, the dialog comes once the user unlocks.
    winrt::fire_and_forget ConfirmClearHistory();

    /// Switches the popup to the settings page (Esc or Back returns to the search). On the lock screen, the settings
    /// open once the user unlocks.
    void ShowSettings();

    /// Light, dark, or whatever Windows uses; applies at once.
    void ApplyTheme(clippy::Theme theme);

    /// For UI automation tests (CLIPPY_UI_REVIEW): show without taking the foreground and stay open when focus
    /// moves elsewhere, so a test can drive the popup and take screenshots of it.
    void EnableReviewMode() noexcept { m_reviewMode = true; }

    /// Ends the popup for good: waits for background work still using the history (a search or an image load),
    /// then really closes the window (until now, closing only hid it). AppHost calls it before it destroys the
    /// services handed to Attach().
    void Shutdown();

    // XAML event handlers
    void OnSearchTextChanged(const Windows::Foundation::IInspectable&,
                             const Microsoft::UI::Xaml::Controls::TextChangedEventArgs&);
    void OnSearchKeyDown(const Windows::Foundation::IInspectable&,
                         const Microsoft::UI::Xaml::Input::KeyRoutedEventArgs& args);
    void OnRootKeyDown(const Windows::Foundation::IInspectable&,
                       const Microsoft::UI::Xaml::Input::KeyRoutedEventArgs& args);
    void OnFilterChanged(const Microsoft::UI::Xaml::Controls::SelectorBar& sender,
                         const Microsoft::UI::Xaml::Controls::SelectorBarSelectionChangedEventArgs&);
    void OnSelectionChanged(const Windows::Foundation::IInspectable&,
                            const Microsoft::UI::Xaml::Controls::SelectionChangedEventArgs&);
    void OnListTapped(const Windows::Foundation::IInspectable&,
                      const Microsoft::UI::Xaml::Input::TappedRoutedEventArgs&);
    void OnListDoubleTapped(const Windows::Foundation::IInspectable&,
                            const Microsoft::UI::Xaml::Input::DoubleTappedRoutedEventArgs&);
    void OnListRightTapped(const Windows::Foundation::IInspectable&,
                           const Microsoft::UI::Xaml::Input::RightTappedRoutedEventArgs& args);
    void OnContainerContentChanging(const Microsoft::UI::Xaml::Controls::ListViewBase&,
                                    const Microsoft::UI::Xaml::Controls::ContainerContentChangingEventArgs& args);
    void OnMoreMenuOpening(const Windows::Foundation::IInspectable&, const Windows::Foundation::IInspectable&);
    void OnPauseClicked(const Windows::Foundation::IInspectable&, const Microsoft::UI::Xaml::RoutedEventArgs&);
    void OnSettingsClicked(const Windows::Foundation::IInspectable&, const Microsoft::UI::Xaml::RoutedEventArgs&);
    void OnBackClicked(const Windows::Foundation::IInspectable&, const Microsoft::UI::Xaml::RoutedEventArgs&);
    void OnQuitClicked(const Windows::Foundation::IInspectable&, const Microsoft::UI::Xaml::RoutedEventArgs&);
    void OnSupportClicked(const Windows::Foundation::IInspectable&, const Microsoft::UI::Xaml::RoutedEventArgs&);
    void OnUnlockClicked(const Windows::Foundation::IInspectable&, const Microsoft::UI::Xaml::RoutedEventArgs&);

private:
    // Window
    void ConfigureWindow();
    void OnActivated(const Windows::Foundation::IInspectable&,
                     const Microsoft::UI::Xaml::WindowActivatedEventArgs& args);

    /// Alt+F4 hides the popup, a close request while it is hidden (taskkill, an installer) quits Clippy, and
    /// only Shutdown() lets the window really close.
    void OnClosing(const Microsoft::UI::Windowing::AppWindow&,
                   const Microsoft::UI::Windowing::AppWindowClosingEventArgs& args);
    void MoveNear(clippy::presentation::PopupAnchor anchor, POINT anchorPoint);
    void PlayEntranceAnimation();

    // Results
    void ResetSearch();
    [[nodiscard]] clippy::SearchQuery CurrentQuery();
    void ShowResults(std::vector<clippy::ClipRecord> results, bool keepSelection);
    void ShowEmptyState();
    void ShowSelectedPreview();
    void LoadRowVisuals(ClipItem& item);

    /// The footer's keyboard hints for the selected clip: "Plain text" for text, "Open" or "Show in folder" for
    /// links and files, nothing but the basics for pictures.
    void ShowHints(const winrt::Clippy::ClipItem& item);

    // Settings

    /// Switches the popup to view, and the focus with it: to the search box, or (not in review mode) to the settings
    /// page's back button or the lock screen's unlock button. The search view shows the results or the empty state,
    /// whichever applies. Switching to the view already shown does nothing.
    void ShowView(PopupView view);

    // Lock

    /// What the popup does once the user gets through the lock.
    enum class AfterUnlock
    {
        ShowSearch,
        ShowSettings,
        ConfirmClearHistory,
    };

    /// Asks Windows Hello, through the host, unless its prompt is already up.
    void RequestUnlock();

    /// Windows Hello answered: show the history (or what was asked for meanwhile), or say why it stays locked.
    void OnUnlockAnswered(clippy::security::HelloStatus status);

    // Commands
    /// Carries out the shortcut the key stands for (presentation::MapSearchKey); false when it is not one.
    [[nodiscard]] bool HandleSearchKey(Windows::System::VirtualKey key);
    [[nodiscard]] winrt::Clippy::ClipItem SelectedItem();
    void MoveSelection(int delta);
    void CycleFilter(int delta);
    void PasteSelected(clippy::paste::PasteMode mode);
    void TogglePinSelected();
    void DeleteSelected();

    /// Ctrl+O: a link opens in the browser, files are shown in Explorer. Returns false for other clips.
    bool OpenSelected();

    /// Puts the text found in the selected picture on the clipboard.
    void CopyRecognizedText(clippy::ClipId id);

    /// Adds the app a clip came from to the apps that are never recorded.
    void ExcludeSourceApp(const std::wstring& exeName);

    /// Shows text in place of the clip count for a few seconds: feedback for actions with no visible result.
    void ShowNotice(const std::wstring& text);

    /// Whether clicking or switching elsewhere may hide the popup now: not while its own dialog or a Windows Hello
    /// prompt is up, and never in review mode.
    [[nodiscard]] bool CanDismiss() const noexcept { return m_shown && !m_dialogOpen && !m_prompting && !m_reviewMode; }

    void ShowContextMenu(const winrt::Clippy::ClipItem& item, const Microsoft::UI::Xaml::UIElement& target,
                         Windows::Foundation::Point position);
    [[nodiscard]] ClipPreview& PreviewPane();
    [[nodiscard]] SettingsPage& SettingsView();

    /// The services handed to Attach(). Throws std::bad_optional_access before Attach() has run.
    [[nodiscard]] PopupServices& Services() { return m_services.value(); }

    /// The search runner. Throws std::bad_optional_access before InitializeComponent() has created it.
    [[nodiscard]] clippy::views::ClipSearch& Search() { return m_search.value(); }

    std::optional<PopupServices> m_services;

    /// The history as shared with work on the thread pool (searches, image loads); revoked by Shutdown().
    std::shared_ptr<clippy::Revocable<clippy::IClipRepository>> m_sharedClips;

    /// Created in InitializeComponent(), because it needs get_weak().
    std::optional<clippy::views::ClipSearch> m_search;

    clippy::views::AppIconProvider m_icons;
    Windows::Foundation::Collections::IObservableVector<Windows::Foundation::IInspectable> m_items{ nullptr };
    std::vector<Microsoft::UI::Xaml::Controls::SelectorBarItem> m_filterItems;
    clippy::ClipFilter m_filter = clippy::ClipFilter::All;

    /// See ShowNotice().
    Microsoft::UI::Dispatching::DispatcherQueueTimer m_noticeTimer{ nullptr };

    bool m_shown = false;

    /// The page that fills the popup.
    PopupView m_view = PopupView::Search;

    /// A deactivation only hides the popup after it really had focus.
    bool m_activatedSinceShown = false;

    /// The clear-history dialog keeps the popup open while it is up.
    bool m_dialogOpen = false;

    /// A Windows Hello prompt is up over the popup: see SetPrompting().
    bool m_prompting = false;

    /// Set by ShowSettings() and ConfirmClearHistory() on the lock screen; every ShowAt() starts over.
    AfterUnlock m_afterUnlock = AfterUnlock::ShowSearch;

    /// Set by Shutdown(): from then on, closing really closes.
    bool m_allowClose = false;

    /// See EnableReviewMode().
    bool m_reviewMode = false;

    /// Set while results are swapped in, to skip redundant previews.
    bool m_updatingSelection = false;

    /// GetTickCount() at the last ShowAt(), the clock WinEvents use.
    DWORD m_shownTick = 0;

    /// When Hide() last ran; the clock's epoch until then.
    std::chrono::steady_clock::time_point m_hiddenAt;
};
}  // namespace winrt::Clippy::implementation

namespace winrt::Clippy::factory_implementation
{
struct PopupWindow : PopupWindowT<PopupWindow, implementation::PopupWindow>
{
};
}  // namespace winrt::Clippy::factory_implementation
