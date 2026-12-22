#pragma once

#include "ClippyCore/Clipboard/ClipboardData.h"
#include "ClippyCore/Domain/IClipRepository.h"

#include <vector>

namespace clippy::imaging
{
class ImageCodec;
}

namespace clippy::paste
{
/// Recreates a stored clip's clipboard formats, so every kind of app finds one it can paste. Formats come richest
/// first: HTML/RTF then text, PNG then a bitmap, or a file list. plainText keeps only CF_UNICODETEXT (for files: their
/// paths).
///
/// Empty when an image clip has lost its PNG. Throws clippy::Error when the clip cannot be read back from the
/// history or its image cannot be decoded. Uses codec, so call it on the codec's thread.
[[nodiscard]] std::vector<clipboard::ClipboardData> BuildClipboardPayload(IClipRepository& clips,
                                                                          const ClipRecord& clip, bool plainText,
                                                                          imaging::ImageCodec& codec);
}  // namespace clippy::paste
