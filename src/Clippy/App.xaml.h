#pragma once

#include "App.xaml.g.h"

#include "Host/AppHost.h"

#include "ClippyCore/Foundation/Log.h"

#include <memory>
#include <optional>

namespace winrt::Clippy::implementation
{
/// The XAML application object. Deliberately thin: it sets up logging, starts AppHost (which owns and wires
/// everything else), reports problems, and tears the host down before the XAML runtime exits.
struct App : AppT<App>
{
    /// Installs the last-resort handler for unhandled XAML exceptions: log them and keep running.
    App();

    /// Called by XAML once the application starts: creates AppHost, or explains why it can't and exits.
    void OnLaunched(const Microsoft::UI::Xaml::LaunchActivatedEventArgs&);

private:
    /// Logs the failure, tells the user and ends the application.
    void FailToStart(const std::wstring& reason);

    /// Destroys the host on the next dispatcher turn (never from inside one of its own calls), then exits.
    void RequestExit();

    /// Process-wide log file. Declared before the host so it outlives it and records its shutdown.
    std::optional<clippy::log::ScopedLogFile> m_logFile;
    std::unique_ptr<clippy::app::AppHost> m_host;
};
}  // namespace winrt::Clippy::implementation
