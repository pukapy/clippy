#include "ClippyCore/Presentation/Formatting.h"

#include <windows.h>

#include <algorithm>
#include <format>

namespace clippy::presentation
{
namespace
{
constexpr std::int64_t kSecondsPerMinute = 60;
constexpr std::int64_t kSecondsPerHour = 3600;
constexpr std::int64_t kJustNowSeconds = 45;
constexpr std::int64_t kDaysShownByName = 7;

/// 1970-01-01 in FILETIME's 100 ns ticks since 1601.
constexpr ULONGLONG kUnixEpochAsFileTime = 116444736000000000ull;
constexpr ULONGLONG kTicksPerMillisecond = 10000;
constexpr ULONGLONG kTicksPerDay = 864000000000ull;

SYSTEMTIME ToLocalTime(UnixMillis time) noexcept
{
    ULARGE_INTEGER ticks{};
    ticks.QuadPart = static_cast<ULONGLONG>(time) * kTicksPerMillisecond + kUnixEpochAsFileTime;
    const FILETIME utc{ ticks.LowPart, ticks.HighPart };
    SYSTEMTIME utcTime{};
    SYSTEMTIME localTime{};
    FileTimeToSystemTime(&utc, &utcTime);
    SystemTimeToTzSpecificLocalTime(nullptr, &utcTime, &localTime);
    return localTime;
}

/// Days since 1601 for a local date. Day boundaries use local calendar days, so "Yesterday" means the previous
/// date, not "24 hours ago".
std::int64_t DayNumber(SYSTEMTIME time) noexcept
{
    time.wHour = time.wMinute = time.wSecond = time.wMilliseconds = 0;
    FILETIME midnight{};
    SystemTimeToFileTime(&time, &midnight);
    const ULARGE_INTEGER ticks{ { midnight.dwLowDateTime, midnight.dwHighDateTime } };
    return static_cast<std::int64_t>(ticks.QuadPart / kTicksPerDay);
}

std::wstring LocalDate(const SYSTEMTIME& time, const wchar_t* pattern)
{
    wchar_t buffer[64] = {};
    GetDateFormatEx(LOCALE_NAME_USER_DEFAULT, 0, &time, pattern, buffer, 64, nullptr);
    return buffer;
}

std::wstring LocalTimeOfDay(const SYSTEMTIME& time)
{
    wchar_t buffer[64] = {};
    GetTimeFormatEx(LOCALE_NAME_USER_DEFAULT, TIME_NOSECONDS, &time, nullptr, buffer, 64);
    return buffer;
}
}  // namespace

std::wstring FormatRelativeTime(UnixMillis time, UnixMillis now)
{
    const std::int64_t seconds = std::max<std::int64_t>(0, (now - time) / 1000);
    if (seconds < kJustNowSeconds)
    {
        return L"now";
    }
    if (seconds < kSecondsPerHour)
    {
        return std::format(L"{}m", std::max<std::int64_t>(1, seconds / kSecondsPerMinute));
    }

    const SYSTEMTIME then = ToLocalTime(time);
    const SYSTEMTIME today = ToLocalTime(now);
    const std::int64_t daysAgo = DayNumber(today) - DayNumber(then);
    if (daysAgo == 0)
    {
        return std::format(L"{}h", seconds / kSecondsPerHour);
    }
    if (daysAgo == 1)
    {
        return L"Yesterday";
    }
    if (daysAgo < kDaysShownByName)
    {
        return LocalDate(then, L"ddd");
    }
    return LocalDate(then, then.wYear == today.wYear ? L"MMM d" : L"MMM d, yyyy");
}

std::wstring FormatTimestamp(UnixMillis time, UnixMillis now)
{
    const SYSTEMTIME then = ToLocalTime(time);
    const SYSTEMTIME today = ToLocalTime(now);
    const std::int64_t daysAgo = DayNumber(today) - DayNumber(then);

    std::wstring day;
    if (daysAgo == 0)
    {
        day = L"Today";
    }
    else if (daysAgo == 1)
    {
        day = L"Yesterday";
    }
    else
    {
        day = LocalDate(then, then.wYear == today.wYear ? L"ddd, MMM d" : L"MMM d, yyyy");
    }
    return std::format(L"{} at {}", day, LocalTimeOfDay(then));
}

std::wstring FormatByteSize(std::int64_t bytes)
{
    constexpr double kKilo = 1024.0;
    const double value = static_cast<double>(bytes);
    if (bytes < 1024)
    {
        return std::format(L"{} B", bytes);
    }
    if (value < kKilo * kKilo)
    {
        return std::format(L"{:.1f} KB", value / kKilo);
    }
    if (value < kKilo * kKilo * kKilo)
    {
        return std::format(L"{:.1f} MB", value / (kKilo * kKilo));
    }
    return std::format(L"{:.2f} GB", value / (kKilo * kKilo * kKilo));
}

std::wstring FormatCount(std::int64_t value)
{
    std::wstring digits = std::to_wstring(value < 0 ? -value : value);
    for (std::ptrdiff_t position = static_cast<std::ptrdiff_t>(digits.size()) - 3; position > 0; position -= 3)
    {
        digits.insert(static_cast<std::size_t>(position), L",");
    }
    return value < 0 ? L"-" + digits : digits;
}
}  // namespace clippy::presentation
