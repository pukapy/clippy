#pragma once

#include <array>
#include <cstdint>
#include <vector>

// Foundation is the dependency-free base layer: errors, text, time, files, logging and paths. Every other module may
// use it; it uses nothing but the standard library and Win32.

namespace clippy
{
/// Owned binary data.
using Bytes = std::vector<std::uint8_t>;

/// A SHA-256 digest.
using Hash256 = std::array<std::uint8_t, 32>;
}  // namespace clippy
