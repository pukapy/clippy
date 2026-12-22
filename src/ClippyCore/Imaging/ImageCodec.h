#pragma once

#include "ClippyCore/Imaging/Pixels.h"

#include <windows.h>

#include <span>

struct IWICImagingFactory;
struct IWICBitmapSource;

namespace clippy::imaging
{
/// Image decoding, encoding and scaling with the Windows Imaging Component (WIC). Covers every way images arrive on
/// the clipboard (PNG, the many DIB layouts) and every way Clippy hands them back (PNG, a classic bitmap,
/// thumbnails).
///
/// Create, use and destroy it on one thread, while that thread has COM initialized: it must be gone before the
/// thread's ComApartment ends, or releasing the WIC factory can crash the process.
///
/// Every method throws clippy::Error when WIC fails or the input is not a usable image.
class ImageCodec
{
public:
    /// Throws clippy::Error when the WIC factory cannot be created (typically: COM not initialized).
    ImageCodec();
    ~ImageCodec();
    ImageCodec(const ImageCodec&) = delete;
    ImageCodec& operator=(const ImageCodec&) = delete;

    /// The first frame of any format WIC understands (PNG, JPEG, BMP, GIF, ...). Images with no pixels or more
    /// than 80 megapixels are rejected.
    [[nodiscard]] Pixels Decode(std::span<const std::uint8_t> encoded);

    /// A CF_DIB or CF_DIBV5 clipboard payload. 32-bit DIBs whose alpha is all zero are treated as opaque.
    [[nodiscard]] Pixels DecodeDib(std::span<const std::uint8_t> dib);

    /// Lossless, alpha included.
    [[nodiscard]] Bytes EncodePng(const Pixels& pixels);

    /// PNG scaled to fit in maxEdge x maxEdge pixels, keeping the aspect ratio; never enlarged.
    [[nodiscard]] Bytes EncodeThumbnail(const Pixels& pixels, std::uint32_t maxEdge);

    /// The image scaled to fit in maxEdge x maxEdge pixels, keeping the aspect ratio; a copy when it already fits.
    [[nodiscard]] Pixels Scale(const Pixels& pixels, std::uint32_t maxEdge);

    /// CF_DIB for apps that don't read PNG: 32-bit, bottom-up, transparency flattened onto white.
    [[nodiscard]] Bytes EncodeDib(const Pixels& pixels);

    /// PNG of the icon at its own size, transparency included. The caller keeps ownership of icon.
    [[nodiscard]] Bytes EncodeIconPng(HICON icon);

private:
    /// Any WIC source as Pixels, enforcing the size limit.
    [[nodiscard]] Pixels ReadPixels(IWICBitmapSource* source);
    [[nodiscard]] Bytes EncodePng(IWICBitmapSource* source);

    IWICImagingFactory* m_factory = nullptr;
};
}  // namespace clippy::imaging
