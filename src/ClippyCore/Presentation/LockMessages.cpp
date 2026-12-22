#include "ClippyCore/Presentation/LockMessages.h"

namespace clippy::presentation
{
using security::HelloStatus;

std::wstring DescribeLockedState(std::optional<HelloStatus> answer)
{
    switch (answer.value_or(HelloStatus::Canceled))
    {
    case HelloStatus::Busy:
        return L"Windows Hello is busy right now. Try again in a moment.";
    case HelloStatus::TooManyAttempts:
        return L"Too many tries. Wait a little, then try again.";
    case HelloStatus::Failed:
        return L"Windows Hello didn't start. Try again.";
    case HelloStatus::Ok:
    case HelloStatus::Canceled:
    case HelloStatus::NotSetUp:
    case HelloStatus::DisabledByPolicy:
        break;
    }
    return L"Confirm it's you with Windows Hello to see your history.";
}

std::wstring DescribeUnlockedWithoutHello(HelloStatus status)
{
    switch (status)
    {
    case HelloStatus::NotSetUp:
        return L"Windows Hello isn't set up, so Clippy didn't ask";
    case HelloStatus::DisabledByPolicy:
        return L"Windows Hello is off on this PC, so Clippy didn't ask";
    case HelloStatus::Ok:
    case HelloStatus::Canceled:
    case HelloStatus::Busy:
    case HelloStatus::TooManyAttempts:
    case HelloStatus::Failed:
        break;
    }
    return {};
}

std::wstring DescribeLockSetting(HelloStatus status)
{
    switch (status)
    {
    case HelloStatus::Ok:
        return L"Ask for your PIN, face or fingerprint before showing your history.";
    case HelloStatus::NotSetUp:
        return L"Needs Windows Hello. Set up a PIN, face or fingerprint in Windows' sign-in options.";
    case HelloStatus::DisabledByPolicy:
        return L"Your organization has turned Windows Hello off on this PC.";
    case HelloStatus::Canceled:
    case HelloStatus::Busy:
    case HelloStatus::TooManyAttempts:
    case HelloStatus::Failed:
        break;
    }
    return L"Windows Hello isn't responding right now. Try again in a moment.";
}
}  // namespace clippy::presentation
