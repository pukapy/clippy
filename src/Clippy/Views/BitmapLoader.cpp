#include "pch.h"
#include "Views/BitmapLoader.h"

#include "ClippyCore/Foundation/Log.h"

namespace clippy::views
{
namespace
{
using winrt::Microsoft::UI::Xaml::Media::Imaging::BitmapImage;
using winrt::Windows::Storage::Streams::DataWriter;
using winrt::Windows::Storage::Streams::InMemoryRandomAccessStream;

/// Feeds the bytes to the bitmap. Fire-and-forget: the image simply appears when decoding is done.
winrt::fire_and_forget LoadAsync(BitmapImage bitmap, Bytes encoded)
{
    try
    {
        InMemoryRandomAccessStream stream;
        DataWriter writer(stream);
        writer.WriteBytes(winrt::array_view<const std::uint8_t>(encoded));
        co_await writer.StoreAsync();
        writer.DetachStream();
        stream.Seek(0);
        co_await bitmap.SetSourceAsync(stream);
    }
    catch (const winrt::hresult_error& error)
    {
        // A damaged image only means an empty thumbnail; it must not take the popup down.
        log::Warning(L"Decode an image: " + std::wstring(error.message()));
    }
}
}  // namespace

BitmapImage CreateBitmap(Bytes encoded, int decodeWidth)
{
    BitmapImage bitmap;
    if (decodeWidth > 0)
    {
        bitmap.DecodePixelType(winrt::Microsoft::UI::Xaml::Media::Imaging::DecodePixelType::Logical);
        bitmap.DecodePixelWidth(decodeWidth);
    }
    LoadAsync(bitmap, std::move(encoded));
    return bitmap;
}
}  // namespace clippy::views
