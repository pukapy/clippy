#pragma once

#include "ClippyCore/Imaging/Pixels.h"

#include <cstdint>
#include <string>

namespace clippy::capture
{
/// Finds the text in a picture (OCR).
///
/// The core knows no OCR engine. The app implements this with Windows' on-device OCR (Windows.Media.Ocr), so the core
/// stays free of WinRT; the tests use a fake.
///
/// Only TextRecognitionService calls it, always on its own thread, which runs in a multithreaded COM apartment.
class ITextRecognizer
{
public:
    virtual ~ITextRecognizer() = default;

    /// Whether recognition can run at all: Windows may have no OCR language installed.
    [[nodiscard]] virtual bool IsAvailable() = 0;

    /// Pictures wider or taller than this many pixels must be scaled down before Recognize().
    [[nodiscard]] virtual std::uint32_t MaxImageDimension() = 0;

    /// The text in the picture, one line of text per line; empty when there is none. Throws clippy::Error when
    /// recognition fails.
    [[nodiscard]] virtual std::wstring Recognize(const imaging::Pixels& pixels) = 0;
};
}  // namespace clippy::capture
