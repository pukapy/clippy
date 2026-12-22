#include "pch.h"
#include "App.xaml.h"

#include "ClippyCore/Foundation/AppPaths.h"
#include "ClippyCore/Foundation/Text.h"

#include <format>

namespace winrt::Clippy::implementation
{
namespace mux = Microsoft::UI::Xaml;

namespace
{
/// "<message> (0x8000FFFF)".
std::wstring Describe(const winrt::hresult_error& error)
{
    const auto code = static_cast<std::uint32_t>(static_cast<std::int32_t>(error.code()));
    return std::format(L"{} (0x{:08X})", std::wstring_view(error.message()), code);
}

/// Names WinRT errors in the core's log (log::Guard), which knows only std::exception by itself.
/// Runs inside a catch block: "throw;" rethrows the exception being handled to find out what it is.
std::wstring DescribeForeignException()
{
    try
    {
        throw;
    }
    catch (const winrt::hresult_error& error)
    {
        return Describe(error);
    }
    catch (...)
    {
        return {};
    }
}
}  // namespace

App::App()
{
    clippy::log::SetForeignExceptionDescriber(&DescribeForeignException);

    UnhandledException([](const Windows::Foundation::IInspectable&, const mux::UnhandledExceptionEventArgs& args) {
        const auto code = static_cast<std::uint32_t>(static_cast<std::int32_t>(args.Exception()));
        clippy::log::Error(std::format(L"Unhandled exception 0x{:08X}: {}", code, std::wstring_view(args.Message())));
        // A tray utility should keep running rather than silently disappear.
        args.Handled(true);
    });
}

// Two kinds of exception reach this layer: clippy::Error (a std::exception) from the core, and winrt::hresult_error
// from WinRT and XAML calls; both are reported with their message.
void App::OnLaunched(const mux::LaunchActivatedEventArgs&)
{
    // Clippy lives in the tray: hiding (or even closing) the popup must not end the application.
    DispatcherShutdownMode(mux::DispatcherShutdownMode::OnExplicitShutdown);

    try
    {
        clippy::AppPaths paths = clippy::AppPaths::Resolve();
        m_logFile.emplace(paths.LogFile());
        m_host = std::make_unique<clippy::app::AppHost>(std::move(paths), clippy::app::LaunchOptions::FromProcess(),
                                                        [this] { RequestExit(); });
    }
    catch (const std::exception& error)
    {
        FailToStart(clippy::text::ToUtf16(error.what()));
    }
    catch (const winrt::hresult_error& error)
    {
        FailToStart(Describe(error));
    }
}

void App::FailToStart(const std::wstring& reason)
{
    clippy::log::Error(L"Clippy couldn't start: " + reason);
    MessageBoxW(nullptr, (L"Clippy couldn't start.\n\n" + reason).c_str(), L"Clippy", MB_ICONERROR | MB_OK);
    Exit();
}

void App::RequestExit()
{
    Microsoft::UI::Dispatching::DispatcherQueue::GetForCurrentThread().TryEnqueue([this] {
        m_host.reset();
        Exit();
    });
}
}  // namespace winrt::Clippy::implementation
