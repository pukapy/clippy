#pragma once

#include "ClippyCore/Foundation/Bytes.h"

#include <cstddef>

namespace clippy::security
{
/// count bytes from the system's preferred cryptographic random number generator (BCryptGenRandom); used for the
/// database key. Throws clippy::Error if it fails.
[[nodiscard]] Bytes RandomBytes(std::size_t count);
}  // namespace clippy::security
