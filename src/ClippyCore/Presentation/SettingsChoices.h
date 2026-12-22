#pragma once

#include "ClippyCore/Domain/Settings.h"

#include <chrono>
#include <cstdint>
#include <span>
#include <string>

namespace clippy::presentation
{
/// "Win + Alt + V"; "None" when no key is set.
[[nodiscard]] std::wstring DescribeHotkey(const Hotkey& hotkey);

/// The shortcuts offered, the default first and "none" last. They avoid combinations apps commonly use themselves:
/// Ctrl+Shift+V is "paste as plain text" in many of them, Ctrl+Alt+V "paste special" in Office.
[[nodiscard]] std::span<const Hotkey> OfferedHotkeys() noexcept;

/// The history size limits offered, in bytes, smallest first. The default limit is one of them.
[[nodiscard]] std::span<const std::int64_t> OfferedHistoryLimits() noexcept;

/// A size limit the way the settings show it: "250 MB", "2 GB".
[[nodiscard]] std::wstring DescribeHistoryLimit(std::int64_t bytes);

/// The lock's grace periods offered (Settings::lockGracePeriod), shortest first. The first, zero, is the default.
[[nodiscard]] std::span<const std::chrono::minutes> OfferedLockGracePeriods() noexcept;

/// When the lock asks again, the way the settings show it: "Every time", "After 5 minutes", "After 1 hour".
[[nodiscard]] std::wstring DescribeLockGracePeriod(std::chrono::minutes period);
}  // namespace clippy::presentation
