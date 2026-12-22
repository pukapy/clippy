#include "ClippyCore/Imaging/ImageCodec.h"

#include "ClippyCore/Foundation/Error.h"
#include "ClippyCore/Foundation/ScopeExit.h"

#include <wincodec.h>
#include <wrl/client.h>

#include <algorithm>
#include <cmath>
#include <cstring>

#pragma comment(lib, "windowscodecs.lib")
#pragma comment(lib, "ole32.lib")

using Microsoft::WRL::ComPtr;

namespace clippy::imaging
{
namespace
{
/// The largest image accepted: about 10K x 8K, already 320 MB as BGRA.
constexpr std::uint64_t kMaxPixels = 80ull * 1000 * 1000;

/// BI_ALPHABITFIELDS, which not every SDK header defines.
constexpr DWORD kBiAlphaBitfields = 6;

bool AlphaIsAllZero(const Bytes& bgra) noexcept
{
    for (std::size_t i = 3; i < bgra.size(); i += 4)
    {
        if (bgra[i] != 0)
        {
            return false;
        }
    }
    return true;
}

/// Wraps a packed DIB in a BITMAPFILEHEADER so WIC's BMP decoder can read it: one code path for every bit depth,
/// compression and row order.
Bytes ToBmpFile(std::span<const std::uint8_t> dib, const BITMAPINFOHEADER& info)
{
    // A plain BITMAPINFOHEADER is followed by its color masks; V4 and V5 headers contain them.
    DWORD masksSize = 0;
    if (info.biSize == sizeof(BITMAPINFOHEADER))
    {
        masksSize = info.biCompression == BI_BITFIELDS ? 12 : (info.biCompression == kBiAlphaBitfields ? 16 : 0);
    }
    DWORD colors = info.biClrUsed;
    if (colors == 0 && info.biBitCount <= 8)
    {
        colors = 1u << info.biBitCount;
    }

    BITMAPFILEHEADER file{};
    file.bfType = 0x4D42;  // "BM"
    file.bfSize = static_cast<DWORD>(sizeof(file) + dib.size());
    file.bfOffBits = static_cast<DWORD>(sizeof(file) + info.biSize + masksSize + colors * sizeof(RGBQUAD));

    Bytes bmp(sizeof(file) + dib.size());
    std::memcpy(bmp.data(), &file, sizeof(file));
    std::memcpy(bmp.data() + sizeof(file), dib.data(), dib.size());
    return bmp;
}
}  // namespace

ImageCodec::ImageCodec()
{
    ThrowIfFailed(CoCreateInstance(CLSID_WICImagingFactory2, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&m_factory)),
                  "Create the WIC imaging factory");
}

ImageCodec::~ImageCodec()
{
    if (m_factory != nullptr)
    {
        m_factory->Release();
    }
}

Pixels ImageCodec::Decode(std::span<const std::uint8_t> encoded)
{
    ComPtr<IWICStream> stream;
    ThrowIfFailed(m_factory->CreateStream(&stream), "CreateStream");
    ThrowIfFailed(stream->InitializeFromMemory(const_cast<BYTE*>(encoded.data()), static_cast<DWORD>(encoded.size())),
                  "InitializeFromMemory");

    ComPtr<IWICBitmapDecoder> decoder;
    ThrowIfFailed(m_factory->CreateDecoderFromStream(stream.Get(), nullptr, WICDecodeMetadataCacheOnDemand, &decoder),
                  "Decode image");
    ComPtr<IWICBitmapFrameDecode> frame;
    ThrowIfFailed(decoder->GetFrame(0, &frame), "Read image frame");
    return ReadPixels(frame.Get());
}

Pixels ImageCodec::DecodeDib(std::span<const std::uint8_t> dib)
{
    if (dib.size() < sizeof(BITMAPINFOHEADER))
    {
        throw Error("The bitmap on the clipboard is truncated");
    }
    BITMAPINFOHEADER info{};
    std::memcpy(&info, dib.data(), sizeof(info));

    // Some apps wrap a whole PNG or JPEG in a DIB header.
    if (info.biCompression == BI_PNG || info.biCompression == BI_JPEG)
    {
        return Decode(dib.subspan(std::min<std::size_t>(info.biSize, dib.size())));
    }

    // Many apps leave the fourth byte of 32-bit DIBs at zero; taken literally, the image would be invisible.
    Pixels pixels = Decode(ToBmpFile(dib, info));
    if (AlphaIsAllZero(pixels.bgra))
    {
        for (std::size_t i = 3; i < pixels.bgra.size(); i += 4)
        {
            pixels.bgra[i] = 0xFF;
        }
    }
    return pixels;
}

Bytes ImageCodec::EncodePng(const Pixels& pixels)
{
    ComPtr<IWICBitmap> bitmap;
    ThrowIfFailed(m_factory->CreateBitmapFromMemory(pixels.width, pixels.height, GUID_WICPixelFormat32bppBGRA,
                                                    pixels.width * 4, static_cast<UINT>(pixels.bgra.size()),
                                                    const_cast<BYTE*>(pixels.bgra.data()), &bitmap),
                  "CreateBitmapFromMemory");
    return EncodePng(bitmap.Get());
}

Bytes ImageCodec::EncodeThumbnail(const Pixels& pixels, std::uint32_t maxEdge)
{
    return EncodePng(Scale(pixels, maxEdge));
}

Pixels ImageCodec::Scale(const Pixels& pixels, std::uint32_t maxEdge)
{
    const std::uint32_t longest = std::max(pixels.width, pixels.height);
    if (longest <= maxEdge)
    {
        return pixels;
    }
    const double scale = static_cast<double>(maxEdge) / longest;
    const auto width = std::max<UINT>(1, static_cast<UINT>(std::lround(pixels.width * scale)));
    const auto height = std::max<UINT>(1, static_cast<UINT>(std::lround(pixels.height * scale)));

    ComPtr<IWICBitmap> bitmap;
    ThrowIfFailed(m_factory->CreateBitmapFromMemory(pixels.width, pixels.height, GUID_WICPixelFormat32bppBGRA,
                                                    pixels.width * 4, static_cast<UINT>(pixels.bgra.size()),
                                                    const_cast<BYTE*>(pixels.bgra.data()), &bitmap),
                  "CreateBitmapFromMemory");

    // Scale premultiplied so transparent edges don't pick up dark halos.
    ComPtr<IWICFormatConverter> premultiplied;
    ThrowIfFailed(m_factory->CreateFormatConverter(&premultiplied), "CreateFormatConverter");
    ThrowIfFailed(premultiplied->Initialize(bitmap.Get(), GUID_WICPixelFormat32bppPBGRA, WICBitmapDitherTypeNone,
                                            nullptr, 0.0, WICBitmapPaletteTypeCustom),
                  "Premultiply");
    ComPtr<IWICBitmapScaler> scaler;
    ThrowIfFailed(m_factory->CreateBitmapScaler(&scaler), "CreateBitmapScaler");
    ThrowIfFailed(scaler->Initialize(premultiplied.Get(), width, height, WICBitmapInterpolationModeHighQualityCubic),
                  "Scale");
    return ReadPixels(scaler.Get());  // back to straight alpha
}

Bytes ImageCodec::EncodeDib(const Pixels& pixels)
{
    BITMAPINFOHEADER info{};
    info.biSize = sizeof(info);
    info.biWidth = static_cast<LONG>(pixels.width);
    info.biHeight = static_cast<LONG>(pixels.height);  // positive height: bottom-up, the most compatible layout
    info.biPlanes = 1;
    info.biBitCount = 32;
    info.biCompression = BI_RGB;
    info.biSizeImage = pixels.width * pixels.height * 4;

    Bytes dib(sizeof(info) + info.biSizeImage);
    std::memcpy(dib.data(), &info, sizeof(info));

    const std::size_t stride = std::size_t{ pixels.width } * 4;
    std::uint8_t* rows = dib.data() + sizeof(info);
    for (std::uint32_t y = 0; y < pixels.height; ++y)
    {
        const std::uint8_t* source = pixels.bgra.data() + y * stride;
        std::uint8_t* target = rows + (pixels.height - 1 - y) * stride;
        for (std::uint32_t x = 0; x < pixels.width; ++x)
        {
            const unsigned alpha = source[x * 4 + 3];
            for (int channel = 0; channel < 3; ++channel)
            {
                const unsigned value = source[x * 4 + channel];
                target[x * 4 + channel] = static_cast<std::uint8_t>((value * alpha + 255 * (255 - alpha) + 127) / 255);
            }
            target[x * 4 + 3] = 0xFF;
        }
    }
    return dib;
}

Bytes ImageCodec::EncodeIconPng(HICON icon)
{
    ComPtr<IWICBitmap> bitmap;
    ThrowIfFailed(m_factory->CreateBitmapFromHICON(icon, &bitmap), "CreateBitmapFromHICON");
    return EncodePng(bitmap.Get());
}

Pixels ImageCodec::ReadPixels(IWICBitmapSource* source)
{
    ComPtr<IWICFormatConverter> converter;
    ThrowIfFailed(m_factory->CreateFormatConverter(&converter), "CreateFormatConverter");
    ThrowIfFailed(converter->Initialize(source, GUID_WICPixelFormat32bppBGRA, WICBitmapDitherTypeNone, nullptr, 0.0,
                                        WICBitmapPaletteTypeCustom),
                  "Convert to BGRA");

    Pixels pixels;
    ThrowIfFailed(converter->GetSize(&pixels.width, &pixels.height), "Read image size");
    if (pixels.width == 0 || pixels.height == 0 || std::uint64_t{ pixels.width } * pixels.height > kMaxPixels)
    {
        throw Error("The image is empty or too large");
    }
    const UINT stride = pixels.width * 4;
    pixels.bgra.resize(std::size_t{ stride } * pixels.height);
    ThrowIfFailed(converter->CopyPixels(nullptr, stride, static_cast<UINT>(pixels.bgra.size()), pixels.bgra.data()),
                  "CopyPixels");
    return pixels;
}

Bytes ImageCodec::EncodePng(IWICBitmapSource* source)
{
    ComPtr<IStream> stream;
    ThrowIfFailed(CreateStreamOnHGlobal(nullptr, TRUE, &stream), "CreateStreamOnHGlobal");

    ComPtr<IWICBitmapEncoder> encoder;
    ThrowIfFailed(m_factory->CreateEncoder(GUID_ContainerFormatPng, nullptr, &encoder), "CreateEncoder");
    ThrowIfFailed(encoder->Initialize(stream.Get(), WICBitmapEncoderNoCache), "Initialize PNG encoder");

    ComPtr<IWICBitmapFrameEncode> frame;
    ComPtr<IPropertyBag2> options;
    ThrowIfFailed(encoder->CreateNewFrame(&frame, &options), "CreateNewFrame");
    ThrowIfFailed(frame->Initialize(options.Get()), "Initialize PNG frame");

    UINT width = 0;
    UINT height = 0;
    ThrowIfFailed(source->GetSize(&width, &height), "Read image size");
    ThrowIfFailed(frame->SetSize(width, height), "SetSize");
    WICPixelFormatGUID format = GUID_WICPixelFormat32bppBGRA;
    ThrowIfFailed(frame->SetPixelFormat(&format), "SetPixelFormat");

    ComPtr<IWICBitmapSource> input = source;
    WICPixelFormatGUID sourceFormat{};
    ThrowIfFailed(source->GetPixelFormat(&sourceFormat), "GetPixelFormat");
    if (sourceFormat != format)
    {
        ComPtr<IWICFormatConverter> converter;
        ThrowIfFailed(m_factory->CreateFormatConverter(&converter), "CreateFormatConverter");
        ThrowIfFailed(
            converter->Initialize(source, format, WICBitmapDitherTypeNone, nullptr, 0.0, WICBitmapPaletteTypeCustom),
            "Convert for PNG");
        input = converter;
    }
    ThrowIfFailed(frame->WriteSource(input.Get(), nullptr), "WriteSource");
    ThrowIfFailed(frame->Commit(), "Commit PNG frame");
    ThrowIfFailed(encoder->Commit(), "Commit PNG");

    // The HGLOBAL behind the stream can be larger than what was written; take the stream size.
    STATSTG stat{};
    ThrowIfFailed(stream->Stat(&stat, STATFLAG_NONAME), "Stat PNG stream");
    HGLOBAL memory = nullptr;
    ThrowIfFailed(GetHGlobalFromStream(stream.Get(), &memory), "GetHGlobalFromStream");
    const auto* data = static_cast<const std::uint8_t*>(GlobalLock(memory));
    if (data == nullptr)
    {
        ThrowLastWin32Error("Lock the PNG stream");
    }
    const ScopeExit unlock([memory] { GlobalUnlock(memory); });
    return Bytes(data, data + static_cast<std::size_t>(stat.cbSize.QuadPart));
}
}  // namespace clippy::imaging
