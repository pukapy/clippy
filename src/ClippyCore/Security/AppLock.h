#pragma once

#include "ClippyCore/Security/HelloStatus.h"

#include <chrono>

namespace clippy::security
{
/// Whether Windows Hello's answer lets the user through the lock.
///
/// - Ok does: Windows Hello confirmed them.
/// - NotSetUp and DisabledByPolicy do too, because Windows Hello can't ask at all then. Getting there means removing
///   the PIN, which Windows only allows after the account's password, or a policy only an administrator can set:
///   steps the person the lock keeps out (someone at the owner's unlocked PC) can't take. Staying locked would only
///   lock the owner out of their own history for good.
/// - Canceled, Busy, TooManyAttempts and Failed don't: the history stays locked, and the user can try again.
[[nodiscard]] bool ConfirmsUser(HelloStatus status) noexcept;

/// The rules of Clippy's lock, apart from Windows Hello itself: whether the popup may show the history now or must
/// first ask the user to confirm it's them.
///
/// - Off, it never asks.
/// - On, the first opening asks. After an unlock, the popup opens without asking again until it has stayed closed
///   for the grace period; a grace period of zero asks at every opening.
/// - Lock() makes the next opening ask, whatever the grace period. Clippy calls it when the PC is locked, goes to
///   sleep or switches to another user.
///
/// A plain value without a clock of its own: callers say how long the popup was closed, so tests need no waiting.
class AppLock
{
public:
    /// The lock as saved in the settings. When enabled, it starts locked.
    AppLock(bool enabled, std::chrono::minutes gracePeriod) noexcept;

    /// The user changed the settings. Turning the lock on doesn't lock out whoever just turned it on (Windows Hello
    /// confirmed them a moment ago): their unlock lasts until the popup next stays closed for the grace period.
    void Configure(bool enabled, std::chrono::minutes gracePeriod) noexcept;

    [[nodiscard]] bool IsEnabled() const noexcept { return m_enabled; }

    /// Call as the popup opens, after it was closed for closedFor. Locks again once the grace period has run out,
    /// then says whether the popup must ask before it shows the history.
    [[nodiscard]] bool LockedOnOpen(std::chrono::steady_clock::duration closedFor) noexcept;

    /// The user got through the lock (ConfirmsUser): the history may be shown.
    void Unlock() noexcept;

    /// Forgets the last unlock, so the next opening asks again.
    void Lock() noexcept;

private:
    bool m_enabled = false;
    bool m_unlocked = false;
    std::chrono::minutes m_gracePeriod{ 0 };
};
}  // namespace clippy::security
