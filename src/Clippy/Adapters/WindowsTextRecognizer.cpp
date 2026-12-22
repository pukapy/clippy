#include "pch.h"
#include "Adapters/WindowsTextRecognizer.h"

#include "ClippyCore/Foundation/Text.h"

#include <winrt/Windows.Graphics.Imaging.h>

#include <cstring>
#include <limits>

namespace clippy::adapters
{
namespace
{
namespace ocr = winrt::Windows::Media::Ocr;
namespace imagingApi = winrt::Windows::Graphics::Imaging;

/// The picture as OCR sees it: every pixel opaque, transparency blended onto white. OCR ignores alpha, so dark text
/// on a transparent background would otherwise read as black on black. Throws clippy::Error unless the buffer holds
/// exactly width * height pixels and fits the 32-bit size of a WinRT buffer.
winrt::Windows::Storage::Streams::Buffer OpaqueBgra(const imaging::Pixels& pixels)
{
    constexpr std::size_t kBytesPerPixel = 4;
    const std::size_t pixelCount = std::size_t{ pixels.width } * pixels.height;
    const std::size_t size = pixels.bgra.size();
    if (size % kBytesPerPixel != 0 || size / kBytesPerPixel != pixelCount ||
        size > std::numeric_limits<std::uint32_t>::max())
    {
        throw Error("Prepare a picture for text recognition: its pixels don't match its size");
    }
    winrt::Windows::Storage::Streams::Buffer buffer(static_cast<std::uint32_t>(size));
    buffer.Length(static_cast<std::uint32_t>(size));
    std::uint8_t* const target = buffer.data();
    std::memcpy(target, pixels.bgra.data(), size);
    for (std::size_t i = 0; i < pixelCount; ++i)
    {
        std::uint8_t* const pixel = target + i * kBytesPerPixel;
        const std::uint32_t alpha = pixel[3];
        for (std::size_t channel = 0; channel < 3; ++channel)
        {
            pixel[channel] = static_cast<std::uint8_t>((pixel[channel] * alpha + 255 * (255 - alpha) + 127) / 255);
        }
        pixel[3] = 0xFF;
    }
    return buffer;
}
}  // namespace

bool WindowsTextRecognizer::IsSupported()
{
    return ocr::OcrEngine::TryCreateFromUserProfileLanguages() != nullptr;
}

bool WindowsTextRecognizer::IsAvailable()
{
    if (!m_engineChecked)
    {
        m_engineChecked = true;
        m_engine = ocr::OcrEngine::TryCreateFromUserProfileLanguages();
    }
    return m_engine != nullptr;
}

std::uint32_t WindowsTextRecognizer::MaxImageDimension()
{
    return ocr::OcrEngine::MaxImageDimension();
}

std::wstring WindowsTextRecognizer::Recognize(const imaging::Pixels& pixels)
{
    try
    {
        const imagingApi::SoftwareBitmap bitmap = imagingApi::SoftwareBitmap::CreateCopyFromBuffer(
            OpaqueBgra(pixels), imagingApi::BitmapPixelFormat::Bgra8, static_cast<std::int32_t>(pixels.width),
            static_cast<std::int32_t>(pixels.height), imagingApi::BitmapAlphaMode::Premultiplied);

        // Blocking on the operation is fine here: the recognition thread is in the multithreaded apartment.
        const ocr::OcrResult result = m_engine.RecognizeAsync(bitmap).get();
        std::wstring text;
        for (const ocr::OcrLine& line : result.Lines())
        {
            if (!text.empty())
            {
                text += L'\n';
            }
            text += line.Text();
        }
        return text;
    }
    catch (const winrt::hresult_error& error)
    {
        throw Error("Recognize text: " + text::ToUtf8(std::wstring_view(error.message())));
    }
}
}  // namespace clippy::adapters
