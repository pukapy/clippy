#pragma once

#include "ClippyCore/Security/HelloStatus.h"

#include <optional>
#include <string>

// What the lock screen, the popup's footer and the settings say about Clippy's lock and Windows Hello.
namespace clippy::presentation
{
/// The lock screen's line under "Clippy is locked": the invitation to unlock while Windows Hello hasn't answered
/// (nullopt) or the user closed its prompt, otherwise what its answer means and what to do.
[[nodiscard]] std::wstring DescribeLockedState(std::optional<security::HelloStatus> answer);

/// The footer's notice after the popup opened without asking because Windows Hello can't ask (NotSetUp or
/// DisabledByPolicy, which security::ConfirmsUser lets through). Empty for every other status.
[[nodiscard]] std::wstring DescribeUnlockedWithoutHello(security::HelloStatus status);

/// The settings' line under the lock switch, once Windows Hello's availability check answered status: what the
/// setting does when Windows Hello is ready (Ok), otherwise why it can't be used.
[[nodiscard]] std::wstring DescribeLockSetting(security::HelloStatus status);
}  // namespace clippy::presentation
