#pragma once

#include "ClippyCore/Capture/ITextRecognizer.h"

#include <winrt/Windows.Media.Ocr.h>

namespace clippy::adapters
{
/// capture::ITextRecognizer on Windows' built-in OCR (Windows.Media.Ocr). Recognition runs on this PC: pictures
/// never leave it. This adapter lives in the app rather than the core because it needs WinRT, which the core itself
/// never depends on.
///
/// Reads text in the languages of the user's Windows profile that have OCR support installed. Construct it on any
/// thread; the engine itself is created on first use, on TextRecognitionService's thread.
class WindowsTextRecognizer final : public capture::ITextRecognizer
{
public:
    /// Whether Windows can recognize text for this user at all, without creating an engine for later use.
    [[nodiscard]] static bool IsSupported();

    bool IsAvailable() override;
    std::uint32_t MaxImageDimension() override;
    std::wstring Recognize(const imaging::Pixels& pixels) override;

private:
    winrt::Windows::Media::Ocr::OcrEngine m_engine{ nullptr };
    bool m_engineChecked = false;
};
}  // namespace clippy::adapters
