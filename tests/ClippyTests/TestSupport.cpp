#include "TestSupport.h"

#include "ClippyCore/Security/SecureRandom.h"
#include "ClippyCore/Storage/Migrations.h"

#include <algorithm>
#include <atomic>
#include <cstring>
#include <format>
#include <fstream>
#include <iterator>
#include <stdexcept>

namespace clippy::test
{
namespace
{
/// Points into the live TestSession; null before main() creates it and after it is gone.
imaging::ImageCodec* g_sharedCodec = nullptr;
}  // namespace

TestSession::TestSession()
{
    g_sharedCodec = &m_codec;
}

TestSession::~TestSession()
{
    g_sharedCodec = nullptr;
}

imaging::ImageCodec& Codec()
{
    if (g_sharedCodec == nullptr)
    {
        throw std::logic_error("Codec() was called without a TestSession (main creates it)");
    }
    return *g_sharedCodec;
}

TempDirectory::TempDirectory()
{
    static std::atomic<int> counter = 0;
    m_path =
        std::filesystem::temp_directory_path() / std::format(L"clippy-test-{}-{}", GetCurrentProcessId(), counter++);
    std::filesystem::create_directories(m_path);
}

TempDirectory::~TempDirectory()
{
    std::error_code ignored;
    std::filesystem::remove_all(m_path, ignored);
}

TestDatabase::TestDatabase() : key(security::RandomBytes(32))
{
    database = storage::Database::Open(File(), key);
    storage::ApplyMigrations(*database);
}

imaging::Pixels TestPixels(std::uint32_t width, std::uint32_t height, bool translucent)
{
    imaging::Pixels pixels{ width, height, Bytes(std::size_t{ width } * height * 4) };
    for (std::uint32_t y = 0; y < height; ++y)
    {
        for (std::uint32_t x = 0; x < width; ++x)
        {
            std::uint8_t* pixel = &pixels.bgra[(std::size_t{ y } * width + x) * 4];
            pixel[0] = static_cast<std::uint8_t>(x * 40 + 10);
            pixel[1] = static_cast<std::uint8_t>(y * 60 + 20);
            pixel[2] = static_cast<std::uint8_t>((x + y) * 25);
            pixel[3] = translucent ? static_cast<std::uint8_t>(255 - x * 30) : 255;
        }
    }
    return pixels;
}

Bytes MakeDib(const imaging::Pixels& pixels, DibLayout layout)
{
    const bool v5 = layout == DibLayout::V5WithAlpha;
    const bool topDown = layout == DibLayout::Rgb32TopDownZeroAlpha;
    const WORD bits = layout == DibLayout::Rgb24BottomUp ? 24 : 32;
    const DWORD compression =
        (layout == DibLayout::Bitfields32WithMasks || layout == DibLayout::V5WithAlpha) ? BI_BITFIELDS : BI_RGB;

    const DWORD stride = ((pixels.width * bits + 31) / 32) * 4;  // DIB rows are padded to whole DWORDs
    const DWORD headerSize = v5 ? sizeof(BITMAPV5HEADER) : sizeof(BITMAPINFOHEADER);
    const DWORD masksSize = (!v5 && compression == BI_BITFIELDS) ? 3 * sizeof(DWORD) : 0;
    Bytes dib(headerSize + masksSize + std::size_t{ stride } * pixels.height, 0);

    BITMAPV5HEADER header{};
    header.bV5Size = headerSize;
    header.bV5Width = static_cast<LONG>(pixels.width);
    header.bV5Height = topDown ? -static_cast<LONG>(pixels.height) : static_cast<LONG>(pixels.height);
    header.bV5Planes = 1;
    header.bV5BitCount = bits;
    header.bV5Compression = compression;
    header.bV5SizeImage = stride * pixels.height;
    if (compression == BI_BITFIELDS)
    {
        header.bV5RedMask = 0x00FF0000;
        header.bV5GreenMask = 0x0000FF00;
        header.bV5BlueMask = 0x000000FF;
        header.bV5AlphaMask = v5 ? 0xFF000000 : 0;
    }
    if (v5)
    {
        header.bV5CSType = LCS_sRGB;
        header.bV5Intent = LCS_GM_IMAGES;
    }
    std::memcpy(dib.data(), &header, headerSize);
    if (masksSize != 0)
    {
        const DWORD masks[3] = { 0x00FF0000, 0x0000FF00, 0x000000FF };
        std::memcpy(dib.data() + headerSize, masks, sizeof(masks));
    }

    std::uint8_t* rows = dib.data() + headerSize + masksSize;
    for (std::uint32_t y = 0; y < pixels.height; ++y)
    {
        const std::uint32_t row = topDown ? y : pixels.height - 1 - y;
        std::uint8_t* target = rows + std::size_t{ row } * stride;
        for (std::uint32_t x = 0; x < pixels.width; ++x)
        {
            const std::uint8_t* source = &pixels.bgra[(std::size_t{ y } * pixels.width + x) * 4];
            std::memcpy(target + std::size_t{ x } * (bits / 8), source, bits / 8);
            if (bits == 32 && !v5)
            {
                target[x * 4 + 3] = 0;  // no alpha in these layouts: apps leave the fourth byte at zero
            }
        }
    }
    return dib;
}

clipboard::ClipboardSnapshot TextSnapshot(std::wstring text, std::wstring exe)
{
    clipboard::ClipboardSnapshot snapshot;
    snapshot.text = std::move(text);
    snapshot.source.exeName = std::move(exe);
    snapshot.source.windowTitle = L"Untitled - Notepad";
    return snapshot;
}

Bytes ReadFileBytes(const std::filesystem::path& file)
{
    std::ifstream stream(file, std::ios::binary);
    return Bytes(std::istreambuf_iterator<char>(stream), std::istreambuf_iterator<char>());
}

bool Contains(const Bytes& haystack, const void* needle, std::size_t size)
{
    const auto* first = static_cast<const std::uint8_t*>(needle);
    return std::search(haystack.begin(), haystack.end(), first, first + size) != haystack.end();
}

std::optional<DWORD> FakeClipboardWriter::Write(std::span<const clipboard::ClipboardData> data)
{
    if (busy)
    {
        return std::nullopt;
    }
    written.assign(data.begin(), data.end());
    return nextSequence++;
}

bool FakeInputSimulator::Activate(HWND window)
{
    activated.push_back(window);
    return true;
}

void FakeInputSimulator::PasteInto(HWND window)
{
    pastedInto.push_back(window);
}

std::wstring FakeTextRecognizer::Recognize(const imaging::Pixels& pixels)
{
    ++calls;
    largestEdgeSeen = std::max({ largestEdgeSeen.load(), pixels.width, pixels.height });
    if (fail)
    {
        throw Error("The fake recognizer was told to fail");
    }
    return m_text;
}
}  // namespace clippy::test
