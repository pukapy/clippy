#include "TestSupport.h"

#include "ClippyCore/Capture/ClipFactory.h"
#include "ClippyCore/Clipboard/ClipboardFormats.h"
#include "ClippyCore/Clipboard/FileDrop.h"
#include "ClippyCore/Paste/ClipboardPayload.h"
#include "ClippyCore/Paste/PasteService.h"
#include "ClippyCore/Storage/SqliteClipRepository.h"

#include <doctest/doctest.h>

using namespace clippy;
using namespace clippy::test;

namespace
{
/// Any non-null handle: the fakes never use it as a real window.
const HWND kTargetWindow = reinterpret_cast<HWND>(static_cast<std::uintptr_t>(0x1234));

/// Stores a text clip that also carries HTML and RTF, as when copying from a browser or Word.
ClipId AddRichText(IClipRepository& clips)
{
    clipboard::ClipboardSnapshot snapshot = TextSnapshot(L"bold words");
    snapshot.html = Bytes{ 'V', 'e', 'r', 's', 'i', 'o', 'n', ':', '0', '.', '9' };
    snapshot.rtf = Bytes{ '{', '\\', 'r', 't', 'f', '1', '}' };
    return clips.Add(*capture::ClipFactory(Codec()).Create(snapshot)).id;
}
}  // namespace

TEST_SUITE("paste")
{
TEST_CASE("text comes back with its formatting first, or plain when asked")
{
    const TestDatabase db;
    storage::SqliteClipRepository clips(*db.database);
    const ClipRecord clip = *clips.Find(AddRichText(clips));

    const auto rich = paste::BuildClipboardPayload(clips, clip, false, Codec());
    REQUIRE(rich.size() == 3);
    CHECK(rich[0].format == clipboard::formats::Html());
    CHECK(rich[1].format == clipboard::formats::Rtf());
    CHECK(rich[2].format == CF_UNICODETEXT);

    const auto plain = paste::BuildClipboardPayload(clips, clip, true, Codec());
    REQUIRE(plain.size() == 1);
    CHECK(plain[0].format == CF_UNICODETEXT);
}

TEST_CASE("images come back as a PNG and a bitmap; files as a copy-only file list")
{
    const TestDatabase db;
    storage::SqliteClipRepository clips(*db.database);
    const capture::ClipFactory factory(Codec());

    clipboard::ClipboardSnapshot image;
    image.png = Codec().EncodePng(TestPixels(8, 8));
    const ClipRecord imageClip = *clips.Find(clips.Add(*factory.Create(image)).id);
    const auto imagePayload = paste::BuildClipboardPayload(clips, imageClip, false, Codec());
    REQUIRE(imagePayload.size() == 2);
    CHECK(imagePayload[0].format == clipboard::formats::Png());
    CHECK(imagePayload[1].format == CF_DIB);

    clipboard::ClipboardSnapshot files;
    const std::vector<std::wstring> paths = { L"C:\\a.txt", L"C:\\b.txt" };
    files.fileDrop = clipboard::BuildFileDrop(paths);
    const ClipRecord filesClip = *clips.Find(clips.Add(*factory.Create(files)).id);
    const auto filesPayload = paste::BuildClipboardPayload(clips, filesClip, false, Codec());
    REQUIRE(filesPayload.size() == 3);
    CHECK(filesPayload[0].format == CF_HDROP);
    CHECK(clipboard::ParseFileDrop(filesPayload[0].bytes) == paths);
    CHECK(filesPayload[1].format == clipboard::formats::PreferredDropEffect());
}

TEST_CASE("pasting writes the clipboard, moves the clip to the top and types into the target")
{
    const TestDatabase db;
    storage::SqliteClipRepository clips(*db.database);
    const ClipId id = AddRichText(clips);
    clips.Add(*capture::ClipFactory(Codec()).Create(TextSnapshot(L"newer clip")));

    FakeClipboardWriter clipboard;
    FakeInputSimulator input;
    paste::PasteService service(clips, Codec(), clipboard, input);

    const auto sequence = service.Paste(id, paste::PasteMode::Paste, kTargetWindow);
    CHECK(sequence == 100u);
    CHECK(clipboard.written.size() == 3);
    CHECK(clips.Search(SearchQuery{}).front().id == id);
    CHECK(input.activated == std::vector<HWND>{ kTargetWindow });
    CHECK(input.pastedInto == std::vector<HWND>{ kTargetWindow });
}

TEST_CASE("copy-only never touches the keyboard; a busy clipboard changes nothing")
{
    const TestDatabase db;
    storage::SqliteClipRepository clips(*db.database);
    const ClipId id = AddRichText(clips);

    FakeClipboardWriter clipboard;
    FakeInputSimulator input;
    paste::PasteService service(clips, Codec(), clipboard, input);

    CHECK(service.Paste(id, paste::PasteMode::CopyOnly, kTargetWindow).has_value());
    CHECK(input.activated.empty());
    CHECK(input.pastedInto.empty());

    clipboard.busy = true;
    CHECK_FALSE(service.Paste(id, paste::PasteMode::Paste, kTargetWindow).has_value());
    CHECK(input.pastedInto.empty());
}
}  // TEST_SUITE("paste")
