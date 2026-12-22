#include "ClippyCore/Presentation/SettingsChoices.h"

#include "ClippyCore/Presentation/Formatting.h"

#include <format>
#include <string_view>

namespace clippy::presentation
{
namespace
{
using namespace hotkey_modifiers;

constexpr std::int64_t kMegabyte = std::int64_t{ 1024 } * 1024;
constexpr std::int64_t kGigabyte = 1024 * kMegabyte;

/// VK_SPACE.
constexpr std::uint32_t kSpaceKey = 0x20;

constexpr Hotkey kHotkeys[] = {
    kDefaultHotkey, Hotkey{ kWin | kShift, 'V' }, Hotkey{ kWin | kAlt, 'C' },
    Hotkey{},  // none: open Clippy from the tray icon only
};

constexpr std::int64_t kHistoryLimits[] = {
    250 * kMegabyte, 500 * kMegabyte, kGigabyte, 2 * kGigabyte, 5 * kGigabyte, 10 * kGigabyte,
};

constexpr std::chrono::minutes kLockGracePeriods[] = {
    std::chrono::minutes(0),
    std::chrono::minutes(5),
    std::chrono::minutes(15),
    std::chrono::hours(1),
};

std::wstring KeyName(std::uint32_t key)
{
    if ((key >= 'A' && key <= 'Z') || (key >= '0' && key <= '9'))
    {
        return std::wstring(1, static_cast<wchar_t>(key));
    }
    if (key == kSpaceKey)
    {
        return L"Space";
    }
    return std::format(L"Key {:#04x}", key);
}
}  // namespace

// Modifiers are named in the order Windows itself uses in its own shortcut hints: Win, Ctrl, Alt, Shift.
std::wstring DescribeHotkey(const Hotkey& hotkey)
{
    if (!hotkey.IsSet())
    {
        return L"None";
    }
    std::wstring description;
    const auto add = [&](std::uint32_t flag, std::wstring_view name) {
        if ((hotkey.modifiers & flag) != 0)
        {
            description += name;
            description += L" + ";
        }
    };
    add(kWin, L"Win");
    add(kControl, L"Ctrl");
    add(kAlt, L"Alt");
    add(kShift, L"Shift");
    return description + KeyName(hotkey.key);
}

std::span<const Hotkey> OfferedHotkeys() noexcept
{
    return kHotkeys;
}

std::span<const std::int64_t> OfferedHistoryLimits() noexcept
{
    return kHistoryLimits;
}

std::wstring DescribeHistoryLimit(std::int64_t bytes)
{
    if (bytes >= kGigabyte && bytes % kGigabyte == 0)
    {
        return std::format(L"{} GB", bytes / kGigabyte);
    }
    if (bytes % kMegabyte == 0)
    {
        return std::format(L"{} MB", bytes / kMegabyte);
    }
    return FormatByteSize(bytes);
}

std::span<const std::chrono::minutes> OfferedLockGracePeriods() noexcept
{
    return kLockGracePeriods;
}

std::wstring DescribeLockGracePeriod(std::chrono::minutes period)
{
    if (period <= std::chrono::minutes::zero())
    {
        return L"Every time";
    }
    if (period % std::chrono::hours(1) == std::chrono::minutes::zero())
    {
        const auto hours = std::chrono::duration_cast<std::chrono::hours>(period).count();
        return std::format(L"After {} {}", hours, hours == 1 ? L"hour" : L"hours");
    }
    const auto minutes = period.count();
    return std::format(L"After {} {}", minutes, minutes == 1 ? L"minute" : L"minutes");
}
}  // namespace clippy::presentation
