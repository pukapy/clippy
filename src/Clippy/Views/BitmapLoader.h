#pragma once

#include "ClippyCore/Foundation/Bytes.h"

namespace clippy::views
{
/// Turns encoded image bytes (PNG thumbnails, app icons, full images) into a BitmapImage that starts decoding
/// immediately and shows up as soon as it is ready.
///
/// Clip images are decrypted in memory and handed to XAML through an in-memory stream: they are never written to a
/// temporary file, which would leave readable copies of clipboard content on disk.
///
/// Call on the UI thread (XAML objects are thread-affine). Decoding itself runs asynchronously inside XAML.
/// @param decodeWidth  Logical width to decode at (0 = natural size). Decoding small saves memory for big images.
[[nodiscard]] winrt::Microsoft::UI::Xaml::Media::Imaging::BitmapImage CreateBitmap(Bytes encoded, int decodeWidth = 0);
}  // namespace clippy::views
