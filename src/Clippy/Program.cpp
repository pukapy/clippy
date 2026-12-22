#include "pch.h"

#include "App.xaml.h"
#include "Shell/SingleInstance.h"

#include "ClippyCore/Foundation/AppPaths.h"
#include "ClippyCore/Foundation/InstanceIdentity.h"

// A custom wWinMain (DISABLE_XAML_GENERATED_MAIN) lets a second launch hand over to the running Clippy before any XAML
// is created. Otherwise it starts the XAML application exactly like the entry point the Windows App SDK 2.x templates
// generate.
//
// The LoadLibrary("Microsoft.ui.xaml.dll") + XamlCheckProcessRequirements() + FreeLibrary step of the 1.x templates is
// left out on purpose: in a self-contained 2.x deployment, loading and unloading the XAML DLL before
// Application::Start leaves every window rendering solid black.
//
// A UI test instance (CLIPPY_UI_REVIEW) runs beside the installed Clippy, and only ever on a scratch history.
int WINAPI wWinMain(_In_ HINSTANCE, _In_opt_ HINSTANCE, _In_ LPWSTR, _In_ int)
{
    const bool test = clippy::app::LaunchOptions::UiReviewRequested();
    const std::optional<std::filesystem::path> scratch = clippy::AppPaths::ScratchRoot();
    if (test && !scratch)
    {
        MessageBoxW(nullptr, L"The UI test mode (CLIPPY_UI_REVIEW) needs a scratch history: set CLIPPY_DATA_DIR.",
                    L"Clippy", MB_ICONERROR | MB_OK);
        return 1;
    }
    const clippy::InstanceIdentity identity =
        test ? clippy::TestInstance(scratch.value()) : clippy::InstalledInstance();

    const clippy::shell::SingleInstance instance(identity.mutexName.c_str());
    if (!instance.IsFirst())
    {
        clippy::shell::SingleInstance::ShowRunningInstance(identity.windowTitle.c_str());
        return 0;
    }

    winrt::init_apartment(winrt::apartment_type::single_threaded);
    winrt::Microsoft::UI::Xaml::Application::Start([](auto&&) { winrt::make<winrt::Clippy::implementation::App>(); });
    return 0;
}
