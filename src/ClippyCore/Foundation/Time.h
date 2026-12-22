#pragma once

#include <chrono>
#include <cstdint>

namespace clippy
{
/// Milliseconds since the Unix epoch (UTC): the one timestamp representation Clippy stores. Local time only appears
/// when formatting for display (Presentation/Formatting.h).
using UnixMillis = std::int64_t;

/// The current wall-clock time. Not monotonic: it follows changes to the system clock.
[[nodiscard]] inline UnixMillis NowUnixMillis() noexcept
{
    using namespace std::chrono;
    return duration_cast<milliseconds>(system_clock::now().time_since_epoch()).count();
}
}  // namespace clippy
