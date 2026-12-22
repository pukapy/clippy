#pragma once

#include "ClippyCore/Foundation/Bytes.h"

#include <cstdint>

namespace clippy::imaging
{
/// A decoded image in the one layout Clippy works with internally: 32-bit BGRA, straight (not premultiplied) alpha,
/// rows top-down without padding, so bgra.size() == width * height * 4. Sizes are in pixels.
struct Pixels
{
    std::uint32_t width = 0;
    std::uint32_t height = 0;
    Bytes bgra;
};
}  // namespace clippy::imaging
