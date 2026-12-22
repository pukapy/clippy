#include "ClippyCore/Security/AppLock.h"

namespace clippy::security
{
bool ConfirmsUser(HelloStatus status) noexcept
{
    switch (status)
    {
    case HelloStatus::Ok:
    case HelloStatus::NotSetUp:
    case HelloStatus::DisabledByPolicy:
        return true;
    case HelloStatus::Canceled:
    case HelloStatus::Busy:
    case HelloStatus::TooManyAttempts:
    case HelloStatus::Failed:
        break;
    }
    return false;
}

AppLock::AppLock(bool enabled, std::chrono::minutes gracePeriod) noexcept
    : m_enabled(enabled), m_gracePeriod(gracePeriod)
{
}

void AppLock::Configure(bool enabled, std::chrono::minutes gracePeriod) noexcept
{
    if (enabled && !m_enabled)
    {
        m_unlocked = true;
    }
    m_enabled = enabled;
    m_gracePeriod = gracePeriod;
}

bool AppLock::LockedOnOpen(std::chrono::steady_clock::duration closedFor) noexcept
{
    if (!m_enabled)
    {
        return false;
    }
    // Forgetting the unlock here, not just answering "locked", matters: a popup closed again without unlocking and
    // reopened a second later must still ask.
    if (closedFor >= m_gracePeriod)
    {
        m_unlocked = false;
    }
    return !m_unlocked;
}

void AppLock::Unlock() noexcept
{
    m_unlocked = true;
}

void AppLock::Lock() noexcept
{
    m_unlocked = false;
}
}  // namespace clippy::security
