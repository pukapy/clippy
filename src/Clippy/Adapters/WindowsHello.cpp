#include "pch.h"
#include "Adapters/WindowsHello.h"

#include <UserConsentVerifierInterop.h>
#include <winrt/Windows.Security.Credentials.UI.h>

namespace clippy::adapters::windows_hello
{
namespace
{
namespace credentials = winrt::Windows::Security::Credentials::UI;
using security::HelloStatus;
using winrt::Microsoft::UI::Dispatching::DispatcherQueue;

HelloStatus FromAvailability(credentials::UserConsentVerifierAvailability availability) noexcept
{
    using Availability = credentials::UserConsentVerifierAvailability;
    switch (availability)
    {
    case Availability::Available:
        return HelloStatus::Ok;
    case Availability::DeviceNotPresent:
    case Availability::NotConfiguredForUser:
        return HelloStatus::NotSetUp;
    case Availability::DisabledByPolicy:
        return HelloStatus::DisabledByPolicy;
    case Availability::DeviceBusy:
        return HelloStatus::Busy;
    }
    return HelloStatus::Failed;
}

HelloStatus FromResult(credentials::UserConsentVerificationResult result) noexcept
{
    using Result = credentials::UserConsentVerificationResult;
    switch (result)
    {
    case Result::Verified:
        return HelloStatus::Ok;
    case Result::Canceled:
        return HelloStatus::Canceled;
    case Result::DeviceNotPresent:
    case Result::NotConfiguredForUser:
        return HelloStatus::NotSetUp;
    case Result::DisabledByPolicy:
        return HelloStatus::DisabledByPolicy;
    case Result::DeviceBusy:
        return HelloStatus::Busy;
    case Result::RetriesExhausted:
        return HelloStatus::TooManyAttempts;
    }
    return HelloStatus::Failed;
}

/// UserConsentVerifier::RequestVerificationAsync can't tell which window a desktop app's prompt belongs to, so it
/// may open behind the popup (which is always on top). The interop variant takes the owner window.
winrt::Windows::Foundation::IAsyncOperation<credentials::UserConsentVerificationResult> RequestVerification(
    HWND owner, const std::wstring& reason)
{
    const auto interop = winrt::get_activation_factory<credentials::UserConsentVerifier, IUserConsentVerifierInterop>();
    const winrt::hstring message(reason);
    winrt::Windows::Foundation::IAsyncOperation<credentials::UserConsentVerificationResult> operation{ nullptr };
    winrt::check_hresult(
        interop->RequestVerificationForWindowAsync(owner, static_cast<HSTRING>(winrt::get_abi(message)),
                                                   winrt::guid_of<decltype(operation)>(), winrt::put_abi(operation)));
    return operation;
}

// The coroutines take their arguments by value: they outlive the caller's stack. Whatever thread an awaited
// operation completes on, they report back on the thread that called them.

winrt::fire_and_forget CheckAvailabilityAsync(Callback done)
{
    const DispatcherQueue caller = DispatcherQueue::GetForCurrentThread();
    HelloStatus status = HelloStatus::Failed;
    try
    {
        status = FromAvailability(co_await credentials::UserConsentVerifier::CheckAvailabilityAsync());
    }
    catch (const std::exception& error)
    {
        log::Exception(L"Ask whether Windows Hello is set up", error);
    }
    catch (...)
    {
        log::ForeignException(L"Ask whether Windows Hello is set up");
    }
    co_await wil::resume_foreground(caller);
    done(status);
}

winrt::fire_and_forget VerifyAsync(HWND owner, std::wstring reason, Callback done)
{
    const DispatcherQueue caller = DispatcherQueue::GetForCurrentThread();
    HelloStatus status = HelloStatus::Failed;
    try
    {
        status = FromResult(co_await RequestVerification(owner, reason));
    }
    catch (const std::exception& error)
    {
        log::Exception(L"Ask Windows Hello to confirm the user", error);
    }
    catch (...)
    {
        log::ForeignException(L"Ask Windows Hello to confirm the user");
    }
    co_await wil::resume_foreground(caller);
    done(status);
}
}  // namespace

void CheckAvailability(Callback done)
{
    CheckAvailabilityAsync(std::move(done));
}

void Verify(HWND owner, std::wstring reason, Callback done)
{
    VerifyAsync(owner, std::move(reason), std::move(done));
}
}  // namespace clippy::adapters::windows_hello
