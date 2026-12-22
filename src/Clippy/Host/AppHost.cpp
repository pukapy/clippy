#include "pch.h"
#include "Host/AppHost.h"

#include "Adapters/WindowsHello.h"
#include "Shell/PackageStartupTask.h"
#include "Shell/RunKeyStartup.h"
#include "Shell/TrayMenu.h"
#include "Views/Popup/PopupWindow.xaml.h"
#include "resource.h"

#include "ClippyCore/Clipboard/ClipboardData.h"
#include "ClippyCore/Foundation/Error.h"
#include "ClippyCore/Platform/ShellActions.h"
#include "ClippyCore/Presentation/Formatting.h"
#include "ClippyCore/Presentation/ProductLinks.h"
#include "ClippyCore/Presentation/SettingsChoices.h"

#include <appmodel.h>
#include <wil/resource.h>

#include <format>

// Each handler here is deliberately short: the real work lives in the core services (capture, recognition, paste,
// storage) and in the shell and view classes. AppHost only decides who reacts to what.

namespace clippy::app
{
namespace
{
using presentation::PopupAnchor;

constexpr wchar_t kBackgroundSwitch[] = L"--background";
constexpr wchar_t kUiReviewVariable[] = L"CLIPPY_UI_REVIEW";

/// Name of the Run value. The installer writes the same one.
constexpr wchar_t kStartupEntryName[] = L"Clippy";

/// The TaskId in Package.appxmanifest.
constexpr wchar_t kStartupTaskId[] = L"ClippyStartup";

/// True for the Store app, which runs with the identity of its MSIX package.
bool HasPackageIdentity()
{
    UINT32 length = 0;
    return GetCurrentPackageFullName(&length, nullptr) != APPMODEL_ERROR_NO_PACKAGE;
}

/// True when Windows started the Store app at sign-in, through its startup task.
bool StartedByStartupTask()
{
    namespace lifecycle = winrt::Microsoft::Windows::AppLifecycle;
    try
    {
        return lifecycle::AppInstance::GetCurrent().GetActivatedEventArgs().Kind() ==
               lifecycle::ExtendedActivationKind::StartupTask;
    }
    catch (const winrt::hresult_error& error)
    {
        log::Warning(L"Couldn't read how Clippy was started: " + std::wstring(error.message()));
        return false;  // starting with the popup open is the harmless default
    }
}

/// A click on the tray icon first takes focus away from the popup, which hides it; a click arriving this
/// soon after that is the same click and must not reopen the popup.
constexpr std::chrono::milliseconds kReopenGuard{ 400 };

/// The full path of Clippy.exe. GetModuleFileName truncates silently when the buffer is too small (it
/// returns the buffer size then), so the buffer grows until the whole path fits.
std::wstring ExecutablePath()
{
    std::wstring path(MAX_PATH, L'\0');
    while (true)
    {
        const DWORD length = GetModuleFileNameW(nullptr, path.data(), static_cast<DWORD>(path.size()));
        if (length == 0)
        {
            ThrowLastWin32Error("Locate Clippy.exe");
        }
        if (length < path.size())
        {
            path.resize(length);
            return path;
        }
        path.resize(path.size() * 2);
    }
}

/// Whether the command line carries switchName as an argument of its own (not merely inside a path).
bool HasSwitch(std::wstring_view switchName)
{
    int count = 0;
    const wil::unique_hlocal_ptr<PWSTR> arguments(CommandLineToArgvW(GetCommandLineW(), &count));
    if (!arguments)
    {
        return false;
    }
    for (int i = 1; i < count; ++i)  // argument 0 is the program itself
    {
        if (CompareStringOrdinal(arguments.get()[i], -1, switchName.data(), static_cast<int>(switchName.size()),
                                 TRUE) == CSTR_EQUAL)
        {
            return true;
        }
    }
    return false;
}

std::wstring StartupCommand()
{
    return std::format(L"\"{}\" {}", ExecutablePath(), kBackgroundSwitch);
}

/// The Store app's startup task when packaged, otherwise the per-user Run key.
/// The startup entry of a UI test instance: always off, and never written, so the installed Clippy's entry stays
/// as the user set it.
class NoStartupRegistration final : public shell::IStartupRegistration
{
public:
    [[nodiscard]] bool IsEnabled() const override { return false; }

    void SetEnabled(bool) override {}
};

std::unique_ptr<shell::IStartupRegistration> CreateStartupRegistration(const InstanceIdentity& instance)
{
    if (instance.test)
    {
        return std::make_unique<NoStartupRegistration>();
    }
    if (HasPackageIdentity())
    {
        return std::make_unique<shell::PackageStartupTask>(kStartupTaskId);
    }
    return std::make_unique<shell::RunKeyStartup>(kStartupEntryName, StartupCommand());
}

/// The tray-sized variant of an icon resource for the current DPI.
platform::UniqueIcon LoadTrayIcon(int resourceId)
{
    const int size = GetSystemMetricsForDpi(SM_CXSMICON, GetDpiForSystem());
    return platform::UniqueIcon(static_cast<HICON>(
        LoadImageW(GetModuleHandleW(nullptr), MAKEINTRESOURCEW(resourceId), IMAGE_ICON, size, size, LR_DEFAULTCOLOR)));
}

POINT CursorPosition()
{
    POINT position{};
    GetCursorPos(&position);
    return position;
}

POINT CenterOf(const RECT& rect)
{
    return POINT{ (rect.left + rect.right) / 2, (rect.top + rect.bottom) / 2 };
}
}  // namespace

LaunchOptions LaunchOptions::FromProcess()
{
    LaunchOptions options;
    options.background = HasSwitch(kBackgroundSwitch) || (HasPackageIdentity() && StartedByStartupTask());
    options.uiReview = UiReviewRequested();
    return options;
}

bool LaunchOptions::UiReviewRequested()
{
    return GetEnvironmentVariableW(kUiReviewVariable, nullptr, 0) != 0;
}

AppHost::AppHost(AppPaths paths, LaunchOptions options, std::function<void()> requestExit)
    : m_requestExit(std::move(requestExit)),
      m_dispatcher(winrt::Microsoft::UI::Dispatching::DispatcherQueue::GetForCurrentThread()),
      m_paths(std::move(paths)),
      m_instance(options.uiReview ? TestInstance(m_paths.Root()) : InstalledInstance()),
      m_storage(storage::HistoryStorage::Open(m_paths)),
      m_uiDatabase(m_storage.Connect()),
      m_captureDatabase(m_storage.Connect()),
      m_clips(*m_uiDatabase),
      m_icons(*m_uiDatabase),
      m_settingsStore(*m_uiDatabase),
      m_captureClips(*m_captureDatabase),
      m_captureIcons(*m_captureDatabase),
      m_settings(m_settingsStore.Load()),
      m_lock(m_settings.lockEnabled, m_settings.lockGracePeriod),
      m_window(m_instance.windowTitle.c_str()),
      m_tray(m_window, { .onClick = [this](POINT at) { TogglePopup(PopupAnchor::Tray, at); },
                         .onContextMenu = [this](POINT at) { ShowTrayMenu(at); } }),
      m_foreground([this](DWORD tick) { OnOtherAppActivated(tick); }),
      m_menuTheme(m_window),
      m_session(m_window, [this] { OnSessionAway(); }),
      m_startup(CreateStartupRegistration(m_instance)),
      m_trayIcon(LoadTrayIcon(IDI_CLIPPY)),
      m_trayIconPaused(LoadTrayIcon(IDI_CLIPPY_PAUSED)),
      m_clipboardWriter(m_window.Handle()),
      m_paste(m_clips, m_codec, m_clipboardWriter, m_input),
      m_capture(m_captureClips, m_captureIcons, capture::CapturePolicy(m_settings),
                [this](const AddResult&) { OnClipCaptured(); }),
      m_recognition(m_captureClips, m_recognizer, m_settings.recognizeText, [this](ClipId) { OnTextRecognized(); })
{
    if (!m_instance.test)
    {
        m_clipboardMonitor.emplace(m_window, [this] { return OnClipboardChanged(); });
        m_hotkey.emplace(m_window, m_settings.hotkey, [this] { TogglePopup(PopupAnchor::Launcher, CursorPosition()); });
    }
    m_window.Subscribe(shell::MessageWindow::kShowPopupMessage, [this](WPARAM, LPARAM) -> std::optional<LRESULT> {
        ShowPopup(PopupAnchor::Launcher, CursorPosition());
        return 0;
    });
    // "taskkill /im Clippy.exe" and installers ask a program to close by sending WM_CLOSE to its top-level
    // windows. Quit properly instead of letting DefWindowProc destroy the window the shell features rely on.
    m_window.Subscribe(WM_CLOSE, [this](WPARAM, LPARAM) -> std::optional<LRESULT> {
        Quit();
        return 0;
    });
    // Signing out, shutting down, and an installer or the Store updating Clippy (through the Restart Manager)
    // all end the session for this process. Quit the normal way; the history is consistent at every commit, so
    // it is safe even if Windows ends the process before the teardown finishes.
    m_window.Subscribe(WM_ENDSESSION, [this](WPARAM ending, LPARAM) -> std::optional<LRESULT> {
        if (ending != FALSE)
        {
            Quit();
        }
        return 0;
    });
    m_menuTheme.Follow(m_settings.theme);

    m_popup = winrt::make<winrt::Clippy::implementation::PopupWindow>();
    Popup().Attach({ m_clips, m_icons, *this, *this });
    if (options.uiReview)
    {
        Popup().EnableReviewMode();
    }

    RefreshTrayIcon();
    Greet(options);
    log::Info(L"Clippy started");
}

AppHost::~AppHost()
{
    // The services the popup uses are destroyed right after this body, so the popup has to stop using them
    // first, including searches and image loads still running on the thread pool.
    if (m_popup)
    {
        Popup().Shutdown();
    }
    log::Info(L"Clippy stopped");
}

void AppHost::Greet(const LaunchOptions& options)
{
    if (!m_instance.test)  // a balloon would only cover what a UI test looks at
    {
        NotifyAtStart();
    }
    if (!m_settings.welcomeShown)
    {
        m_settings.welcomeShown = true;
        SaveSettings();
    }
    if (!options.background)
    {
        ShowPopup(PopupAnchor::Launcher, CursorPosition());
    }
}

void AppHost::NotifyAtStart()
{
    const std::wstring shortcut = presentation::DescribeHotkey(m_settings.hotkey);
    if (m_storage.StartedFresh())
    {
        m_tray.Notify(L"Clippy started a fresh history",
                      L"The previous history couldn't be decrypted with this Windows account, so it was set aside.");
    }
    else if (m_settings.hotkey.IsSet() && m_hotkey && !m_hotkey->IsRegistered())
    {
        m_tray.Notify(L"Clippy is running",
                      shortcut + L" is taken by another app. Pick another shortcut in Clippy's settings, or "
                                 L"click Clippy's icon by the clock.");
    }
    else if (!m_settings.welcomeShown)
    {
        // Windows 11 puts a new tray icon under ^ until the user moves it, so say where to find it.
        m_tray.Notify(L"Clippy is running",
                      m_settings.hotkey.IsSet()
                          ? L"Everything you copy is kept, encrypted. Press " + shortcut +
                                L" to search it. Clippy's icon is by the clock, under ^ until you drag it out."
                          : L"Everything you copy is kept, encrypted. Click Clippy's icon by the clock to search "
                            L"it; it's under ^ until you drag it out.");
    }
}

bool AppHost::OnClipboardChanged()
{
    if (m_settings.recordingPaused)
    {
        return true;
    }
    clipboard::ReadResult read = m_clipboardReader.Read(m_window.Handle());
    switch (read.outcome)
    {
    case clipboard::ReadOutcome::Busy:
        return false;
    case clipboard::ReadOutcome::Captured:
        m_capture.Submit(std::move(read.snapshot));
        return true;
    case clipboard::ReadOutcome::Private:
    case clipboard::ReadOutcome::Unsupported:
        return true;
    }
    return true;
}

void AppHost::OnClipCaptured()
{
    m_recognition.Wake();  // thread-safe; finds nothing to do unless the clip was a picture
    Post([this] { OnHistoryChanged(); });
}

void AppHost::OnTextRecognized()
{
    Post([this] {
        if (Popup().IsShown())
        {
            Popup().Refresh();
        }
    });
}

void AppHost::Post(std::function<void()> action)
{
    m_dispatcher.TryEnqueue([action = std::move(action), alive = std::weak_ptr<bool>(m_alive)] {
        if (alive.lock())
        {
            action();
        }
    });
}

void AppHost::ShowPopup(PopupAnchor anchor, POINT cursor)
{
    // Remember where the user was working before the popup takes the foreground.
    m_pasteTarget = m_foreground.PasteTarget();

    // An open popup stays as it is; a closed one asks again once the lock's grace period has run out.
    auto& popup = Popup();
    const bool locked = popup.IsShown() ? popup.IsLocked() : m_lock.LockedOnOpen(popup.TimeSinceHidden());

    std::optional<RECT> trayBounds = anchor == PopupAnchor::Tray ? m_tray.Bounds() : std::nullopt;
    popup.ShowAt(anchor, trayBounds ? CenterOf(*trayBounds) : cursor, locked);
}

void AppHost::TogglePopup(PopupAnchor anchor, POINT cursor)
{
    auto& popup = Popup();
    if (popup.IsShown())
    {
        popup.Hide();
        return;
    }
    if (anchor == PopupAnchor::Tray && popup.TimeSinceHidden() < kReopenGuard)
    {
        return;
    }
    ShowPopup(anchor, cursor);
}

void AppHost::OnOtherAppActivated(DWORD tick)
{
    // A Windows callback, which may come while start-up is still building the popup.
    if (m_popup)
    {
        log::Guard(L"Dismiss the popup", [&] { Popup().OnOtherAppActivated(tick); });
    }
}

void AppHost::OnSessionAway()
{
    if (!m_lock.IsEnabled())
    {
        return;
    }
    m_lock.Lock();
    // The popup must not keep showing the history behind the lock screen. Like any Windows callback, this one may
    // come while start-up is still building the popup.
    if (m_popup && Popup().IsShown())
    {
        Popup().Hide();
    }
}

void AppHost::AskWindowsHello(std::wstring reason, std::function<void(security::HelloStatus)> done)
{
    auto& popup = Popup();
    if (popup.IsPrompting())
    {
        // One prompt at a time; the answer still comes later, as callers expect.
        Post([done = std::move(done)] { done(security::HelloStatus::Busy); });
        return;
    }
    popup.SetPrompting(true);  // the prompt takes the foreground, which would otherwise close the popup
    adapters::windows_hello::Verify(
        popup.WindowHandle(), std::move(reason),
        [this, alive = std::weak_ptr<bool>(m_alive), done = std::move(done)](security::HelloStatus status) {
            if (!alive.lock())
            {
                return;
            }
            Popup().SetPrompting(false);
            done(status);
        });
}

winrt::Clippy::implementation::PopupWindow& AppHost::Popup() const
{
    return *winrt::get_self<winrt::Clippy::implementation::PopupWindow>(m_popup);
}

void AppHost::ShowTrayMenu(POINT at)
{
    const shell::TrayMenuState state{ m_settings.recordingPaused, LaunchesAtSignIn(),
                                      m_settings.hotkey.IsSet() ? presentation::DescribeHotkey(m_settings.hotkey)
                                                                : std::wstring() };
    switch (shell::ShowTrayMenu(m_window.Handle(), at, state))
    {
    case shell::TrayCommand::Open:
        ShowPopup(PopupAnchor::Tray, at);
        break;
    case shell::TrayCommand::TogglePause:
    {
        Settings settings = m_settings;
        settings.recordingPaused = !settings.recordingPaused;
        ApplySettings(settings);
        break;
    }
    case shell::TrayCommand::ToggleLaunchAtSignIn:
        SetLaunchesAtSignIn(!LaunchesAtSignIn());
        break;
    case shell::TrayCommand::Settings:
        ShowPopup(PopupAnchor::Tray, at);
        Popup().ShowSettings();
        break;
    case shell::TrayCommand::ClearHistory:
        ShowPopup(PopupAnchor::Tray, at);
        Popup().ConfirmClearHistory();
        break;
    case shell::TrayCommand::Support:
        if (!platform::OpenWithDefaultApp(presentation::links::kSupport))
        {
            MessageBeep(MB_ICONWARNING);
        }
        break;
    case shell::TrayCommand::Quit:
        Quit();
        break;
    case shell::TrayCommand::None:
        break;
    }
}

void AppHost::RefreshTrayIcon()
{
    const std::int64_t count = log::Try(L"Count clips", [&] { return m_clips.Count(); }).value_or(0);

    const std::wstring_view name = m_instance.test ? L"Clippy (test)" : L"Clippy";
    const std::wstring tooltip =
        m_settings.recordingPaused
            ? std::format(L"{} · paused", name)
            : std::format(L"{} · {} {}", name, presentation::FormatCount(count), count == 1 ? L"clip" : L"clips");
    m_tray.Show((m_settings.recordingPaused ? m_trayIconPaused : m_trayIcon).Get(), tooltip);
}

void AppHost::SaveSettings()
{
    log::Guard(L"Save settings", [this] { m_settingsStore.Save(m_settings); });
    m_capture.SetPolicy(capture::CapturePolicy(m_settings));
}

void AppHost::Paste(ClipId id, paste::PasteMode mode)
{
    const std::optional<DWORD> clipboardChange =
        log::Try(L"Paste a clip", [&] { return m_paste.Paste(id, mode, m_pasteTarget); }).value_or(std::nullopt);
    if (!clipboardChange)
    {
        MessageBeep(MB_ICONWARNING);
        return;
    }
    if (m_clipboardMonitor)
    {
        m_clipboardMonitor->IgnoreChange(*clipboardChange);  // our own write is not a new clip
    }
    Popup().Hide();
}

void AppHost::CopyText(std::wstring_view text)
{
    const clipboard::ClipboardData data = clipboard::UnicodeText(std::wstring(text));
    const std::optional<DWORD> written =
        log::Try(L"Copy text", [&] { return m_clipboardWriter.Write({ &data, 1 }); }).value_or(std::nullopt);
    if (!written)
    {
        MessageBeep(MB_ICONWARNING);
        return;
    }
    Popup().Hide();
}

void AppHost::OnHistoryChanged()
{
    RefreshTrayIcon();
    Popup().Refresh();
}

void AppHost::Unlock(std::function<void(security::HelloStatus)> done)
{
    // AskWindowsHello runs this only while AppHost is alive, so this is still valid then.
    AskWindowsHello(L"Unlock your clipboard history", [this, done = std::move(done)](security::HelloStatus status) {
        if (security::ConfirmsUser(status))
        {
            m_lock.Unlock();
        }
        done(status);
    });
}

void AppHost::Quit()
{
    m_requestExit();
}

Settings AppHost::CurrentSettings() const
{
    return m_settings;
}

views::ApplySettingsResult AppHost::ApplySettings(const Settings& requested)
{
    Settings settings = requested;
    auto result = views::ApplySettingsResult::Applied;
    if (m_hotkey && settings.hotkey != m_settings.hotkey && !m_hotkey->Change(settings.hotkey))
    {
        result = views::ApplySettingsResult::ShortcutTaken;
        m_hotkey->Change(m_settings.hotkey);  // keep the shortcut that worked
        settings.hotkey = m_settings.hotkey;
    }
    const bool limitLowered = settings.maxHistoryBytes < m_settings.maxHistoryBytes;

    m_settings = std::move(settings);
    SaveSettings();
    m_lock.Configure(m_settings.lockEnabled, m_settings.lockGracePeriod);
    m_recognition.SetEnabled(m_settings.recognizeText);
    m_menuTheme.Follow(m_settings.theme);
    Popup().ApplyTheme(m_settings.theme);
    if (limitLowered)
    {
        m_capture.RequestTrim();
    }
    RefreshTrayIcon();
    Popup().UpdateStatus();
    return result;
}

bool AppHost::LaunchesAtSignIn() const
{
    return log::Try(L"Read the startup setting", [&] { return m_startup->IsEnabled(); }).value_or(false);
}

void AppHost::SetLaunchesAtSignIn(bool enabled)
{
    log::Guard(L"Change the startup setting", [&] { m_startup->SetEnabled(enabled); });
}

views::HistoryUsage AppHost::Usage()
{
    return log::Try(L"Measure the history",
                    [&] { return views::HistoryUsage{ m_clips.Count(), m_clips.StorageBytes() }; })
        .value_or(views::HistoryUsage{});
}

bool AppHost::CanRecognizeText() const
{
    return adapters::WindowsTextRecognizer::IsSupported();
}

void AppHost::CheckWindowsHello(std::function<void(security::HelloStatus)> done)
{
    adapters::windows_hello::CheckAvailability(
        [alive = std::weak_ptr<bool>(m_alive), done = std::move(done)](security::HelloStatus status) {
            if (alive.lock())
            {
                done(status);
            }
        });
}

void AppHost::ConfirmUser(std::wstring reason, std::function<void(security::HelloStatus)> done)
{
    AskWindowsHello(std::move(reason), std::move(done));
}

std::wstring AppHost::DataFolder() const
{
    return m_paths.Root().wstring();
}

void AppHost::OpenDataFolder()
{
    platform::OpenWithDefaultApp(DataFolder());
}
}  // namespace clippy::app
