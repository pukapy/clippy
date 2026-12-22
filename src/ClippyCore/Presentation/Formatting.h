#pragma once

#include "ClippyCore/Foundation/Time.h"

#include <cstdint>
#include <string>

// Presentation holds the UI's decisions without any UI framework: what the user sees, as plain strings and numbers,
// so it can be unit-tested. The WinUI views only render it.
namespace clippy::presentation
{
/// Compact age for list rows: "now", "4m", "3h", "Yesterday", "Mon", "Dec 3", "Dec 3, 2025".
[[nodiscard]] std::wstring FormatRelativeTime(UnixMillis time, UnixMillis now);

/// "Today at 2:32 PM", "Yesterday at 9:10 AM", "Wed, Dec 3 at 6:05 PM", "Dec 3, 2025 at 6:05 PM".
[[nodiscard]] std::wstring FormatTimestamp(UnixMillis time, UnixMillis now);

/// "512 B", "4.2 KB", "1.5 MB", "2.00 GB".
[[nodiscard]] std::wstring FormatByteSize(std::int64_t bytes);

/// "12,345".
[[nodiscard]] std::wstring FormatCount(std::int64_t value);
}  // namespace clippy::presentation
