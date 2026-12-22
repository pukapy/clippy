#include "TestSupport.h"

#include "ClippyCore/Capture/CapturePolicy.h"
#include "ClippyCore/Capture/CaptureService.h"
#include "ClippyCore/Capture/ClipFactory.h"
#include "ClippyCore/Capture/TextRecognitionService.h"
#include "ClippyCore/Clipboard/FileDrop.h"
#include "ClippyCore/Storage/SqliteAppIconCache.h"
#include "ClippyCore/Storage/SqliteClipRepository.h"

#include <doctest/doctest.h>

#include <chrono>
#include <future>
#include <thread>

using namespace clippy;
using namespace clippy::test;
using namespace std::chrono_literals;

TEST_SUITE("capture")
{
TEST_CASE("files win over text, and text wins over the picture Excel and Word add")
{
    const capture::ClipFactory factory(Codec());

    clipboard::ClipboardSnapshot files = TextSnapshot(L"ignored");
    const std::vector<std::wstring> paths = { L"C:\\work\\report.pdf", L"D:\\photos\\holiday 2026.jpg" };
    files.fileDrop = clipboard::BuildFileDrop(paths);
    const auto filesClip = factory.Create(files);
    REQUIRE(filesClip);
    CHECK(filesClip->kind == ClipKind::Files);
    CHECK(filesClip->preview == L"report.pdf + 1 more");
    CHECK(filesClip->text == L"C:\\work\\report.pdf\nD:\\photos\\holiday 2026.jpg");

    clipboard::ClipboardSnapshot cells = TextSnapshot(L"A1\tB1\r\nA2\tB2");
    cells.png = Codec().EncodePng(TestPixels(4, 4));
    const auto cellsClip = factory.Create(cells);
    REQUIRE(cellsClip);
    CHECK(cellsClip->kind == ClipKind::Text);
}

TEST_CASE("an image copied as PNG and as a bitmap is the same clip")
{
    const capture::ClipFactory factory(Codec());
    const imaging::Pixels pixels = TestPixels(40, 30);

    clipboard::ClipboardSnapshot asPng;
    asPng.png = Codec().EncodePng(pixels);
    clipboard::ClipboardSnapshot asBitmap;
    asBitmap.dib = MakeDib(pixels, DibLayout::Rgb32TopDownZeroAlpha);

    const auto fromPng = factory.Create(asPng);
    const auto fromBitmap = factory.Create(asBitmap);
    REQUIRE(fromPng);
    REQUIRE(fromBitmap);
    CHECK(fromPng->contentHash == fromBitmap->contentHash);
    CHECK(fromPng->width == 40);
    CHECK(fromPng->payloads.size() == 2);  // full PNG and thumbnail
}

TEST_CASE("the policy keeps password managers out, case-insensitively")
{
    const capture::CapturePolicy policy;
    CHECK_FALSE(policy.AllowsSource(ClipSource{ L"KeePassXC.exe" }));
    CHECK_FALSE(policy.AllowsSource(ClipSource{ L"1Password.exe" }));
    CHECK(policy.AllowsSource(ClipSource{ L"notepad.exe" }));
    CHECK(policy.AllowsSource(ClipSource{}));  // unknown source: keep it
}

TEST_CASE("the capture service stores snapshots in the background and skips excluded apps")
{
    const TestDatabase db;
    storage::SqliteClipRepository clips(*db.database);
    storage::SqliteAppIconCache icons(*db.database);

    std::promise<AddResult> captured;
    capture::CaptureService service(clips, icons, capture::CapturePolicy(),
                                    [&](const AddResult& result) { captured.set_value(result); });

    service.Submit(TextSnapshot(L"secret from a vault", L"keepass.exe"));  // dropped by the policy
    service.Submit(TextSnapshot(L"hello from notepad"));

    auto result = captured.get_future();
    REQUIRE(result.wait_for(10s) == std::future_status::ready);
    CHECK(result.get().inserted);
    CHECK(clips.Count() == 1);
    CHECK(clips.Search(SearchQuery{ L"vault" }).empty());
}

TEST_CASE("files remember whether they were copied or cut, never their content")
{
    const TestDatabase db;
    storage::SqliteClipRepository clips(*db.database);
    const capture::ClipFactory factory(Codec());
    const std::vector<std::wstring> paths = { L"C:\\work\\big video.mp4" };

    clipboard::ClipboardSnapshot cut;
    cut.fileDrop = clipboard::BuildFileDrop(paths);
    cut.dropEffect = kDropEffectMove;
    const ClipId id = clips.Add(*factory.Create(cut)).id;
    const auto effect = clips.LoadPayload(id, payloads::kFileDropEffect);
    REQUIRE(effect.has_value());
    REQUIRE(effect->size() == 4);
    CHECK((*effect)[0] == kDropEffectMove);
    CHECK(clips.Find(id)->sizeBytes < 1024);  // a location, not the file

    clipboard::ClipboardSnapshot copied;  // the same file copied later: no longer "cut"
    copied.fileDrop = clipboard::BuildFileDrop(paths);
    clips.Add(*factory.Create(copied));
    CHECK((*clips.LoadPayload(id, payloads::kFileDropEffect))[0] == 1);
}

TEST_CASE("pictures are searched for text in the background")
{
    const TestDatabase db;
    storage::SqliteClipRepository clips(*db.database);
    clipboard::ClipboardSnapshot image;
    image.png = Codec().EncodePng(TestPixels(40, 30));
    const ClipId picture = clips.Add(*capture::ClipFactory(Codec()).Create(image)).id;

    FakeTextRecognizer recognizer(L"Invoice 4821\nTotal due $1,284.00");
    recognizer.maxDimension = 20;  // the 40 x 30 picture must arrive scaled down
    std::promise<ClipId> recognized;
    const capture::TextRecognitionService service(clips, recognizer, true,
                                                  [&](ClipId id) { recognized.set_value(id); });

    auto done = recognized.get_future();
    REQUIRE(done.wait_for(10s) == std::future_status::ready);
    CHECK(done.get() == picture);
    CHECK(recognizer.largestEdgeSeen <= 20);
    CHECK(clips.Search(SearchQuery{ L"invoice" }).size() == 1);
    CHECK(clips.ImagesAwaitingTextRecognition(10).empty());
}

TEST_CASE("text recognition waits while switched off, and a failing picture isn't retried")
{
    const TestDatabase db;
    storage::SqliteClipRepository clips(*db.database);
    clipboard::ClipboardSnapshot image;
    image.png = Codec().EncodePng(TestPixels(40, 30));
    const ClipId picture = clips.Add(*capture::ClipFactory(Codec()).Create(image)).id;

    FakeTextRecognizer recognizer(L"unused");
    recognizer.fail = true;
    std::promise<void> recognized;
    capture::TextRecognitionService service(clips, recognizer, false, [&](ClipId) { recognized.set_value(); });

    std::this_thread::sleep_for(200ms);
    CHECK(recognizer.calls == 0);  // switched off

    service.SetEnabled(true);
    auto done = recognized.get_future();
    REQUIRE(done.wait_for(10s) == std::future_status::ready);
    CHECK(recognizer.calls == 1);
    CHECK(clips.ImagesAwaitingTextRecognition(10).empty());  // marked done, with no text
    CHECK(clips.LoadRecognizedText(picture).empty());
}
}  // TEST_SUITE("capture")
