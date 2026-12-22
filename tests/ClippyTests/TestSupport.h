#pragma once

#include "ClippyCore/Capture/ITextRecognizer.h"
#include "ClippyCore/Clipboard/ClipboardSnapshot.h"
#include "ClippyCore/Clipboard/IClipboardWriter.h"
#include "ClippyCore/Imaging/ImageCodec.h"
#include "ClippyCore/Platform/ComApartment.h"
#include "ClippyCore/Platform/IInputSimulator.h"
#include "ClippyCore/Storage/Database.h"

#include <atomic>
#include <filesystem>
#include <memory>
#include <string>
#include <vector>

namespace clippy::test
{
/// A fresh directory under %TEMP%, deleted again when the object goes away.
class TempDirectory
{
public:
    TempDirectory();
    ~TempDirectory();
    TempDirectory(const TempDirectory&) = delete;
    TempDirectory& operator=(const TempDirectory&) = delete;

    [[nodiscard]] const std::filesystem::path& Path() const noexcept { return m_path; }

private:
    std::filesystem::path m_path;
};

/// An encrypted, migrated database in a temporary directory, with a random key. Tests may reset database to
/// close it, then inspect File() or reopen it with key.
struct TestDatabase
{
    TestDatabase();

    TempDirectory directory;
    Bytes key;
    std::unique_ptr<storage::Database> database;

    [[nodiscard]] std::filesystem::path File() const { return directory.Path() / L"clippy.db"; }
};

/// What the whole test run shares: COM on the test thread and one image codec. main() creates exactly one.
///
/// Owning both fixes their lifetimes: members are destroyed in reverse order, so the codec releases its WIC
/// factory while COM is still initialized. (A function-local static codec would only be destroyed after main
/// returns, once COM is gone, and crash the process on exit.)
class TestSession
{
public:
    TestSession();
    ~TestSession();
    TestSession(const TestSession&) = delete;
    TestSession& operator=(const TestSession&) = delete;

private:
    platform::ComApartment m_com;
    imaging::ImageCodec m_codec;
};

/// The image codec shared by all tests. Valid while the TestSession exists.
[[nodiscard]] imaging::ImageCodec& Codec();

/// A small image with distinct colors per pixel, so a swapped channel or flipped row fails a comparison;
/// optionally with alpha varying across each row.
[[nodiscard]] imaging::Pixels TestPixels(std::uint32_t width, std::uint32_t height, bool translucent = false);

/// DIB layouts that real apps put on the clipboard.
enum class DibLayout
{
    /// The classic layout: 24-bit rows, stored bottom-up.
    Rgb24BottomUp,

    /// 32-bit rows, top-down, with the fourth byte left at zero. What many apps put on the clipboard.
    Rgb32TopDownZeroAlpha,

    /// BITMAPINFOHEADER followed by three color masks.
    Bitfields32WithMasks,

    /// BITMAPV5HEADER with an alpha mask.
    V5WithAlpha,
};

/// A clipboard DIB payload as another app would produce it.
[[nodiscard]] Bytes MakeDib(const imaging::Pixels& pixels, DibLayout layout);

/// A snapshot as if text was copied in exe; the window title is always "Untitled - Notepad".
[[nodiscard]] clipboard::ClipboardSnapshot TextSnapshot(std::wstring text, std::wstring exe = L"notepad.exe");

/// The raw bytes of a file; empty when it cannot be read.
[[nodiscard]] Bytes ReadFileBytes(const std::filesystem::path& file);

/// Whether the size bytes at needle occur anywhere in haystack.
[[nodiscard]] bool Contains(const Bytes& haystack, const void* needle, std::size_t size);

/// IClipboardWriter fake: keeps the last write instead of touching the real clipboard. While busy is set,
/// Write fails like a clipboard held by another app; otherwise it returns nextSequence and increments it.
class FakeClipboardWriter final : public clipboard::IClipboardWriter
{
public:
    std::optional<DWORD> Write(std::span<const clipboard::ClipboardData> data) override;

    bool busy = false;
    DWORD nextSequence = 100;

    /// The formats of the last successful write.
    std::vector<clipboard::ClipboardData> written;
};

/// IInputSimulator fake: records the windows it was asked to activate and paste into, and never types.
/// Activate always succeeds.
class FakeInputSimulator final : public platform::IInputSimulator
{
public:
    bool Activate(HWND window) override;
    void PasteInto(HWND window) override;

    std::vector<HWND> activated;
    std::vector<HWND> pastedInto;
};

/// ITextRecognizer fake: "finds" a fixed text in every picture, or fails when told to. Its counters are atomic,
/// because TextRecognitionService calls it on its own thread while the test reads them.
class FakeTextRecognizer final : public capture::ITextRecognizer
{
public:
    explicit FakeTextRecognizer(std::wstring text) : m_text(std::move(text)) {}

    bool IsAvailable() override { return true; }
    std::uint32_t MaxImageDimension() override { return maxDimension; }
    std::wstring Recognize(const imaging::Pixels& pixels) override;

    /// What MaxImageDimension() reports. Set it before the service starts.
    std::uint32_t maxDimension = 4096;

    /// Makes Recognize throw. Set it before the service starts.
    bool fail = false;

    std::atomic<int> calls = 0;
    std::atomic<std::uint32_t> largestEdgeSeen = 0;

private:
    std::wstring m_text;
};
}  // namespace clippy::test
