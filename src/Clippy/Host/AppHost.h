#pragma once

#include "Adapters/WindowsTextRecognizer.h"
#include "Shell/ClipboardMonitor.h"
#include "Shell/ForegroundTracker.h"
#include "Shell/GlobalHotkey.h"
#include "Shell/MenuTheme.h"
#include "Shell/IStartupRegistration.h"
#include "Shell/MessageWindow.h"
#include "Shell/SessionMonitor.h"
#include "Shell/TrayIcon.h"
#include "Views/Popup/IPopupHost.h"
#include "Views/Settings/ISettingsHost.h"

#include "ClippyCore/Capture/CaptureService.h"
#include "ClippyCore/Capture/TextRecognitionService.h"
#include "ClippyCore/Clipboard/ClipboardReader.h"
#include "ClippyCore/Clipboard/ClipboardWriter.h"
#include "ClippyCore/Domain/Settings.h"
#include "ClippyCore/Foundation/AppPaths.h"
#include "ClippyCore/Foundation/InstanceIdentity.h"
#include "ClippyCore/Foundation/Log.h"
#include "ClippyCore/Imaging/ImageCodec.h"
#include "ClippyCore/Paste/PasteService.h"
#include "ClippyCore/Platform/AppIcon.h"
#include "ClippyCore/Platform/InputSimulator.h"
#include "ClippyCore/Presentation/PopupPlacement.h"
#include "ClippyCore/Security/AppLock.h"
#include "ClippyCore/Storage/Database.h"
#include "ClippyCore/Storage/HistoryStorage.h"
#include "ClippyCore/Storage/SqliteAppIconCache.h"
#include "ClippyCore/Storage/SqliteClipRepository.h"
#include "ClippyCore/Storage/SqliteSettingsStore.h"

#include <winrt/Clippy.h>

#include <functional>
#include <memory>

namespace winrt::Clippy::implementation
{
struct PopupWindow;
}

namespace clippy::app
{
/// How Clippy was started.
struct LaunchOptions
{
    /// Started at sign-in: stay quietly in the tray instead of opening the popup. The Run key passes
    /// "--background"; the Store app's startup task activates it with kind StartupTask.
    bool background = false;

    /// Test setting CLIPPY_UI_REVIEW=1: a UI test instance, on the scratch history in CLIPPY_DATA_DIR and beside an
    /// installed Clippy. It never records the clipboard, registers no shortcut and leaves the startup entry alone.
    /// Its popup opens without taking the foreground and stays open when focus moves elsewhere, so UI automation
    /// can drive it and take screenshots of it.
    bool uiReview = false;

    /// Reads this process's command line, activation and environment. Other arguments are ignored.
    [[nodiscard]] static LaunchOptions FromProcess();

    /// Whether CLIPPY_UI_REVIEW is set. Unlike FromProcess(), it reads only the environment, so it is safe before
    /// the COM apartment exists.
    [[nodiscard]] static bool UiReviewRequested();
};

/// The composition root and application controller: owns every long-lived object and wires them together.
///
/// - Builds the whole object graph by hand, in this order: storage, repositories, the capture, recognition and paste
///   services, shell integration, the popup. No service locator, no globals; every dependency is passed in explicitly.
/// - Routes events: clipboard changes go to the capture service, captured pictures to text recognition, tray clicks
///   and the hotkey open the popup, switching to another app hides it, a second Clippy.exe asks this one to show
///   itself, locking the PC locks Clippy.
/// - Keeps Clippy's lock (security::AppLock): decides whether the popup opens locked, and asks Windows Hello.
/// - Implements the views' ports, IPopupHost and ISettingsHost: the application-level actions and the settings.
///
/// Exactly one exists, created by App::OnLaunched on the UI thread and destroyed there before XAML exits. Everything
/// runs on the UI thread except CaptureService and TextRecognitionService, which report back through the
/// DispatcherQueue.
///
/// Member declaration order is construction order: each member is declared after everything it depends on, and
/// destruction runs in reverse (the popup and services go before the storage they use).
class AppHost final : public views::IPopupHost, public views::ISettingsHost
{
public:
    /// Builds and starts everything. Throws clippy::Error when the history cannot be opened.
    /// @param paths        Where the history, key and log live.
    /// @param requestExit  Ends the XAML application. It is called from inside AppHost, so it must defer the
    ///                     actual teardown (destroying AppHost, then Application::Exit) to the dispatcher.
    AppHost(AppPaths paths, LaunchOptions options, std::function<void()> requestExit);
    ~AppHost() override;
    AppHost(const AppHost&) = delete;
    AppHost& operator=(const AppHost&) = delete;

    // IPopupHost
    void Paste(ClipId id, paste::PasteMode mode) override;
    void CopyText(std::wstring_view text) override;
    void OnHistoryChanged() override;
    void Unlock(std::function<void(security::HelloStatus)> done) override;
    void Quit() override;

    // ISettingsHost
    [[nodiscard]] Settings CurrentSettings() const override;
    views::ApplySettingsResult ApplySettings(const Settings& requested) override;
    [[nodiscard]] bool LaunchesAtSignIn() const override;
    void SetLaunchesAtSignIn(bool enabled) override;
    [[nodiscard]] views::HistoryUsage Usage() override;
    [[nodiscard]] bool CanRecognizeText() const override;
    void CheckWindowsHello(std::function<void(security::HelloStatus)> done) override;
    void ConfirmUser(std::wstring reason, std::function<void(security::HelloStatus)> done) override;
    [[nodiscard]] std::wstring DataFolder() const override;
    void OpenDataFolder() override;

private:
    /// Reads the clipboard after a change and hands the snapshot to the capture service.
    /// @returns false when another app still holds the clipboard, so the monitor retries.
    bool OnClipboardChanged();

    /// Capture-thread callback: wakes text recognition (the clip may be a picture) and has the UI refreshed.
    void OnClipCaptured();

    /// Recognition-thread callback: a picture's text changes its row title, so a visible popup is refreshed.
    void OnTextRecognized();

    /// Runs action on the UI thread soon, unless AppHost is gone by then. Callable from any thread.
    void Post(std::function<void()> action);

    /// Remembers the paste target, then opens the popup above the tray icon (Tray; at the cursor while the icon
    /// sits in the overflow area) or centered on the monitor under the cursor (Launcher).
    void ShowPopup(presentation::PopupAnchor anchor, POINT cursor);

    /// Tray click and hotkey: closes an open popup, otherwise opens it. A tray click that arrives right after
    /// the same click took focus away (and so hid the popup) is ignored rather than reopening it.
    void TogglePopup(presentation::PopupAnchor anchor, POINT cursor);

    /// The user switched to another app at tick (GetTickCount): an open popup gets out of the way.
    void OnOtherAppActivated(DWORD tick);

    /// The PC was locked, went to sleep or switched users: with the lock on, Clippy locks and the popup closes.
    void OnSessionAway();

    /// Shows Windows Hello's prompt in front of the popup, which stays open meanwhile, and hands its answer to done,
    /// unless AppHost is gone by then.
    void AskWindowsHello(std::wstring reason, std::function<void(security::HelloStatus)> done);

    /// Shows the tray menu at the given screen point and carries out the chosen command.
    void ShowTrayMenu(POINT at);

    /// Tray icon and tooltip: the clip count, or the dimmed icon while recording is paused.
    void RefreshTrayIcon();

    /// Persists m_settings and gives the capture thread a policy built from them.
    void SaveSettings();

    /// The notification at start (NotifyAtStart; none in a UI test instance), then the initial popup.
    void Greet(const LaunchOptions& options);

    /// The first-run notification, or a warning: the shortcut is taken, or the history was reset.
    void NotifyAtStart();

    /// The implementation object behind m_popup (the projected type only exposes the WinRT interface).
    [[nodiscard]] winrt::Clippy::implementation::PopupWindow& Popup() const;

    // Application
    std::function<void()> m_requestExit;
    winrt::Microsoft::UI::Dispatching::DispatcherQueue m_dispatcher{ nullptr };

    /// Callbacks posted to the dispatcher hold a weak reference to this, so none runs after AppHost is gone.
    std::shared_ptr<bool> m_alive = std::make_shared<bool>(true);

    // Storage
    AppPaths m_paths;

    /// The installed app, or a UI test instance on a scratch history.
    InstanceIdentity m_instance;

    storage::HistoryStorage m_storage;

    /// Used on the UI thread.
    std::unique_ptr<storage::Database> m_uiDatabase;

    /// Used by the capture and recognition threads.
    std::unique_ptr<storage::Database> m_captureDatabase;

    storage::SqliteClipRepository m_clips;
    storage::SqliteAppIconCache m_icons;
    storage::SqliteSettingsStore m_settingsStore;
    storage::SqliteClipRepository m_captureClips;
    storage::SqliteAppIconCache m_captureIcons;
    Settings m_settings;

    /// Whether the popup must ask Windows Hello before it shows the history.
    security::AppLock m_lock;

    // Shell
    shell::MessageWindow m_window;
    shell::TrayIcon m_tray;

    /// Not in a UI test instance, which never records the clipboard.
    std::optional<shell::ClipboardMonitor> m_clipboardMonitor;

    /// Not in a UI test instance, which registers no shortcut.
    std::optional<shell::GlobalHotkey> m_hotkey;

    shell::ForegroundTracker m_foreground;
    shell::MenuThemeSync m_menuTheme;
    shell::SessionMonitor m_session;

    /// The Run key, the Store app's startup task, or a stand-in that is always off in a UI test instance.
    std::unique_ptr<shell::IStartupRegistration> m_startup;

    platform::UniqueIcon m_trayIcon;
    platform::UniqueIcon m_trayIconPaused;

    /// Where the next paste goes: the app that had the foreground when the popup opened.
    HWND m_pasteTarget = nullptr;

    // Use cases
    imaging::ImageCodec m_codec;
    clipboard::ClipboardReader m_clipboardReader;
    clipboard::ClipboardWriter m_clipboardWriter;
    platform::InputSimulator m_input;
    paste::PasteService m_paste;
    capture::CaptureService m_capture;
    adapters::WindowsTextRecognizer m_recognizer;
    capture::TextRecognitionService m_recognition;

    // View
    winrt::Clippy::PopupWindow m_popup{ nullptr };
};
}  // namespace clippy::app
